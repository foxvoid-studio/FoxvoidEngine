#include "HttpClient.hpp"

#ifdef __EMSCRIPTEN__
    #include <cstdint>
    #include <cstring>
    #include <utility>
    #include <vector>
    #include <emscripten/fetch.h>
#else
    #include <algorithm>
    #include <chrono>
    #include <cstdint>
    #include <exception>
    #include <iostream>
    #include <memory>
    #include <mutex>
    #include <thread>
    #include <utility>
    #include <network/httplib.h>
    #include "core/utils/MainThreadDispatcher.hpp"
#endif

#ifdef __EMSCRIPTEN__

#pragma region WebAssembly implementation

namespace {
    struct FetchContext {
        HttpClient::SuccessCallback onSuccess;
        HttpClient::ErrorCallback onError;
        std::string requestBody;
        std::vector<std::string> headerStrings;
        std::vector<const char*> customHeaders;
    };

    void OnFetchSuccess(emscripten_fetch_t* fetch) {
        FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);
        HttpResponse response = {fetch->status, ""};
        if (fetch->numBytes > 0) {
            response.body = std::string(fetch->data, fetch->numBytes);
        }

        if (ctx->onSuccess) ctx->onSuccess(response);
        delete ctx;

        emscripten_fetch_close(fetch);
    }

    void OnFetchError(emscripten_fetch_t* fetch) {
        FetchContext* ctx = static_cast<FetchContext*>(fetch->userData);

        if (ctx->onError) ctx->onError("HTTP Request Failed. Status: " + std::to_string(fetch->status));
        delete ctx;

        emscripten_fetch_close(fetch);
    }

    void StartFetch(const char* method, const std::string& url, const std::unordered_map<std::string, std::string>& headers, const std::string& body, HttpClient::SuccessCallback onSuccess, HttpClient::ErrorCallback onError, float timeout) {
        emscripten_fetch_attr_t attr;
        emscripten_fetch_attr_init(&attr);
        strcpy(attr.requestMethod, method);
        attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;

        // The browser only offers a limit on the whole request
        attr.timeoutMSecs = static_cast<uint32_t>(timeout * 1000.0f);

        // Freed by OnFetchSuccess or OnFetchError
        FetchContext* ctx = new FetchContext{std::move(onSuccess), std::move(onError), body, {}, {}};
        attr.userData = ctx;
        attr.onsuccess = OnFetchSuccess;
        attr.onerror = OnFetchError;

        if (!ctx->requestBody.empty()) {
            attr.requestData = ctx->requestBody.c_str();
            attr.requestDataSize = ctx->requestBody.size();
        }

        for (const auto& pair : headers) {
            ctx->headerStrings.push_back(pair.first);
            ctx->headerStrings.push_back(pair.second);
        }
        for (const auto& str : ctx->headerStrings) {
            ctx->customHeaders.push_back(str.c_str());
        }
        ctx->customHeaders.push_back(nullptr);
        attr.requestHeaders = ctx->customHeaders.data();

        emscripten_fetch(&attr, url.c_str());
    }
}

void HttpClient::Get(const std::string& url, const std::unordered_map<std::string, std::string>& headers, SuccessCallback onSuccess, ErrorCallback onError, float timeout) {
    StartFetch("GET", url, headers, "", std::move(onSuccess), std::move(onError), timeout);
}

void HttpClient::Post(const std::string& url, const std::unordered_map<std::string, std::string>& headers, const std::string& body, SuccessCallback onSuccess, ErrorCallback onError, float timeout) {
    StartFetch("POST", url, headers, body, std::move(onSuccess), std::move(onError), timeout);
}

// The browser owns the main loop: the Engine is never destroyed and there is no editor
void HttpClient::CancelAll() {}
void HttpClient::Shutdown() {}

#pragma endregion

#else

#pragma region Desktop / Mobile implementation

namespace {
    // Everything a request thread needs. It holds no callback, so a thread can never
    // run or destroy Python objects, whatever the moment it ends.
    struct RequestData {
        uint64_t id = 0;
        bool isPost = false;
        std::string url;
        std::unordered_map<std::string, std::string> headers;
        std::string body;
        float timeout = HttpClient::DEFAULT_TIMEOUT;
    };

    struct RequestResult {
        bool succeeded = false;
        HttpResponse response{0, ""};
        std::string error;
    };

    struct RequestCallbacks {
        HttpClient::SuccessCallback onSuccess;
        HttpClient::ErrorCallback onError;
    };

    // Shared with the request threads, which keep it alive if they outlive the engine
    struct SharedState {
        std::mutex mutex;
        bool isShutDown = false;
    };

    std::shared_ptr<SharedState> s_sharedState = std::make_shared<SharedState>();

    // Main thread only
    std::unordered_map<uint64_t, RequestCallbacks> s_pendingRequests;
    uint64_t s_nextRequestId = 1;

    // Helper to split a full URL (e.g. "https://example.com/api/...") into Base URL and Path
    void ParseUrl(const std::string& fullUrl, std::string& baseUrl, std::string& path) {
        size_t protocolEnd = fullUrl.find("://");
        size_t pathStart = fullUrl.find("/", protocolEnd != std::string::npos ? protocolEnd + 3 : 0);

        if (pathStart != std::string::npos) {
            baseUrl = fullUrl.substr(0, pathStart);
            path = fullUrl.substr(pathStart);
        }
        else {
            baseUrl = fullUrl;
            path = "/";
        }
    }

    // Runs on the request thread and blocks until the request ends
    RequestResult PerformRequest(const RequestData& request) {
        const std::string method = request.isPost ? "POST" : "GET";
        RequestResult result;

        try {
            std::string baseUrl, path;
            ParseUrl(request.url, baseUrl, path);

            httplib::Client client(baseUrl);
            client.set_connection_timeout(std::chrono::duration<float>(std::min(request.timeout, HttpClient::MAX_CONNECTION_TIMEOUT)));
            client.set_read_timeout(std::chrono::duration<float>(request.timeout));

            httplib::Headers headers;
            for (const auto& pair : request.headers) {
                headers.insert({pair.first, pair.second});
            }

            std::string contentType = "application/json";
            auto it = request.headers.find("Content-Type");
            if (it != request.headers.end()) contentType = it->second;

            auto response = request.isPost
                ? client.Post(path, headers, request.body, contentType)
                : client.Get(path, headers);

            if (response) {
                result.succeeded = true;
                result.response = {response->status, response->body};
            } else {
                result.error = "HTTP " + method + " Failed with httplib error code: " + std::to_string(static_cast<int>(response.error()));
            }
        } catch (const std::exception& e) {
            result.error = "HTTP " + method + " Fatal Exception: " + e.what();
        }

        return result;
    }

    // Runs on the main thread
    void CompleteRequest(uint64_t id, const RequestResult& result) {
        auto it = s_pendingRequests.find(id);
        if (it == s_pendingRequests.end()) return; // Cancelled in the meantime

        // Leave the table first: a callback may start or cancel requests
        RequestCallbacks callbacks = std::move(it->second);
        s_pendingRequests.erase(it);

        if (result.succeeded) {
            if (callbacks.onSuccess) callbacks.onSuccess(result.response);
        } else {
            if (callbacks.onError) callbacks.onError(result.error);
        }
    }

    // Runs on the request thread. Holding the mutex guarantees that nothing
    // reaches the dispatcher once Shutdown() has returned.
    void PostResult(SharedState& state, uint64_t id, RequestResult result) {
        std::lock_guard<std::mutex> lock(state.mutex);
        if (state.isShutDown) return;

        MainThreadDispatcher::RunOnMainThread([id, result = std::move(result)]() {
            CompleteRequest(id, result);
        });
    }

    void StartRequest(RequestData request, HttpClient::SuccessCallback onSuccess, HttpClient::ErrorCallback onError) {
        {
            std::lock_guard<std::mutex> lock(s_sharedState->mutex);
            if (s_sharedState->isShutDown) {
                std::cerr << "[HttpClient] Request ignored, the engine is shutting down: " << request.url << std::endl;
                return;
            }
        }

        const uint64_t id = s_nextRequestId++;
        request.id = id;
        s_pendingRequests[id] = {std::move(onSuccess), std::move(onError)};

        try {
            // Detached: a blocked connection cannot be interrupted, so nobody waits for the thread
            std::thread([state = s_sharedState, request = std::move(request)]() {
                PostResult(*state, request.id, PerformRequest(request));
            }).detach();
        } catch (const std::exception& e) {
            // The system refused to create the thread
            RequestResult result;
            result.error = std::string("HTTP request could not start: ") + e.what();
            PostResult(*s_sharedState, id, std::move(result));
        }
    }
}

void HttpClient::Get(const std::string& url, const std::unordered_map<std::string, std::string>& headers, SuccessCallback onSuccess, ErrorCallback onError, float timeout) {
    RequestData request;
    request.url = url;
    request.headers = headers;
    request.timeout = timeout;
    StartRequest(std::move(request), std::move(onSuccess), std::move(onError));
}

void HttpClient::Post(const std::string& url, const std::unordered_map<std::string, std::string>& headers, const std::string& body, SuccessCallback onSuccess, ErrorCallback onError, float timeout) {
    RequestData request;
    request.isPost = true;
    request.url = url;
    request.headers = headers;
    request.body = body;
    request.timeout = timeout;
    StartRequest(std::move(request), std::move(onSuccess), std::move(onError));
}

void HttpClient::CancelAll() {
    // Empty the table before destroying the callbacks: a Python destructor may use HttpClient
    std::unordered_map<uint64_t, RequestCallbacks> cancelled;
    cancelled.swap(s_pendingRequests);
}

void HttpClient::Shutdown() {
    {
        std::lock_guard<std::mutex> lock(s_sharedState->mutex);
        s_sharedState->isShutDown = true;
    }
    CancelAll();
}

#pragma endregion

#endif
