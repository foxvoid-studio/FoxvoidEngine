#pragma once

#include <string>
#include <functional>
#include <unordered_map>

struct HttpResponse {
    int statusCode;
    std::string body;
};

// Asynchronous HTTP: a thread per request on desktop, emscripten_fetch on the Web.
// Callbacks always stay on the main thread: the request threads never own or destroy them.
class [[gnu::visibility("default")]] HttpClient {
    public:
        using SuccessCallback = std::function<void(const HttpResponse&)>;
        using ErrorCallback = std::function<void(const std::string&)>;

        // Longest wait for data from the server, in seconds
        static constexpr float DEFAULT_TIMEOUT = 30.0f;

        // Longest wait for the connection, in seconds. A shorter request timeout also applies to it.
        static constexpr float MAX_CONNECTION_TIMEOUT = 10.0f;

        // Performs an asynchronous HTTP GET request. Must be called from the main thread.
        static void Get(
            const std::string& url,
            const std::unordered_map<std::string, std::string>& headers,
            SuccessCallback onSuccess,
            ErrorCallback onError,
            float timeout = DEFAULT_TIMEOUT
        );

        // Performs an asynchronous HTTP POST request. Must be called from the main thread.
        static void Post(
            const std::string& url,
            const std::unordered_map<std::string, std::string>& headers,
            const std::string& body,
            SuccessCallback onSuccess,
            ErrorCallback onError,
            float timeout = DEFAULT_TIMEOUT
        );

        // Drops the callbacks of every pending request, without waiting for the threads.
        // The server may still receive and process these requests. No effect on the Web.
        static void CancelAll();

        // Cancels every request and refuses new ones.
        // Must be called before the Python interpreter stops. No effect on the Web.
        static void Shutdown();
};
