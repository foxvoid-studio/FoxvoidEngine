#include "scripting/ScriptBindings.hpp"
#include <iostream>
#include <memory> 
#include <pybind11/stl.h>
#include <pybind11/functional.h> 

#include <network/HttpClient.hpp>

// ==========================================
// ASYNC PYTHON CALLBACK MANAGER (BULLETPROOF)
// ==========================================

// The GIL MUST be locked even in WebAssembly. 
// Otherwise, Pybind11 will corrupt memory when managing object reference counts.
#define SAFE_GIL_ACQUIRE() py::gil_scoped_acquire acquire;

#define EXECUTE_PYTHON_CALLBACK(code_block) \
    try { \
        SAFE_GIL_ACQUIRE() \
        code_block \
    } catch (const py::error_already_set& e) { \
        std::cerr << "[Python Async Error] " << e.what() << std::endl; \
    } catch (const std::exception& e) { \
        std::cerr << "[C++ Async Error] " << e.what() << std::endl; \
    }

struct PyAsyncContext {
    py::object onSuccess;
    py::object onError;
    py::object extra; 

    PyAsyncContext(py::object success, py::object error, py::object ex = py::none()) 
        : onSuccess(success), onError(error), extra(ex) {}

    ~PyAsyncContext() {
        // C++ destructors are implicitly noexcept. 
        // Emscripten destroying C++ lambdas from the JS event loop can cause Pybind11 
        // to throw exceptions if the Python thread state is lost or corrupted.
        // We MUST wrap GIL acquisition and object destruction in a try-catch to prevent std::terminate.
        try {
            SAFE_GIL_ACQUIRE()
            onSuccess = py::object(); 
            onError = py::object();
            extra = py::object();
        } catch (const std::exception& e) {
            std::cerr << "[PyAsyncContext] Safely caught exception during memory cleanup: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "[PyAsyncContext] Safely caught unknown exception during cleanup." << std::endl;
        }
    }
};

void BindNetwork(py::module_& m) {
    py::class_<HttpResponse>(m, "HttpResponse")
        .def_readonly("status_code", &HttpResponse::statusCode)
        .def_readonly("body", &HttpResponse::body);

    py::class_<HttpClient>(m, "HttpClient")
        .def_static("get", [](const std::string& url, py::dict pyHeaders, py::object onSuccess, py::object onError) {
            try {
                auto ctx = std::make_shared<PyAsyncContext>(onSuccess, onError);
                std::unordered_map<std::string, std::string> headers;
                for (auto item : pyHeaders) {
                    headers[py::cast<std::string>(item.first)] = py::cast<std::string>(item.second);
                }

                HttpClient::Get(url, headers, 
                    [ctx](const HttpResponse& response) {
                        EXECUTE_PYTHON_CALLBACK({
                            if (!ctx->onSuccess.is_none()) { ctx->onSuccess(response); }
                        })
                    },
                    [ctx](const std::string& err) {
                        EXECUTE_PYTHON_CALLBACK({
                            if (!ctx->onError.is_none()) { ctx->onError(err); } 
                            else { std::cerr << "[HttpClient] GET Error: " << err << std::endl; }
                        })
                    }
                );
            } catch (const std::exception& e) { std::cerr << "[HttpClient] Fatal Sync Error in GET: " << e.what() << std::endl; }
        }, py::arg("url"), py::arg("headers") = py::dict(), py::arg("on_success") = py::none(), py::arg("on_error") = py::none())
        
        .def_static("post", [](const std::string& url, py::dict pyHeaders, const std::string& body, py::object onSuccess, py::object onError) {
            try {
                auto ctx = std::make_shared<PyAsyncContext>(onSuccess, onError);
                std::unordered_map<std::string, std::string> headers;
                for (auto item : pyHeaders) {
                    headers[py::cast<std::string>(item.first)] = py::cast<std::string>(item.second);
                }

                HttpClient::Post(url, headers, body,
                    [ctx](const HttpResponse& response) {
                        EXECUTE_PYTHON_CALLBACK({
                            if (!ctx->onSuccess.is_none()) { ctx->onSuccess(response); }
                        })
                    },
                    [ctx](const std::string& err) {
                        EXECUTE_PYTHON_CALLBACK({
                            if (!ctx->onError.is_none()) { ctx->onError(err); } 
                            else { std::cerr << "[HttpClient] POST Error: " << err << std::endl; }
                        })
                    }
                );
            } catch (const std::exception& e) { std::cerr << "[HttpClient] Fatal Sync Error in POST: " << e.what() << std::endl; }
        }, py::arg("url"), py::arg("headers") = py::dict(), py::arg("body") = "", py::arg("on_success") = py::none(), py::arg("on_error") = py::none());
}
