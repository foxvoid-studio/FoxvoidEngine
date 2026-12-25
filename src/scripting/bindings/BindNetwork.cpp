#include "scripting/ScriptBindings.hpp"
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>

#include <network/HttpClient.hpp>

namespace {
    // Python callbacks of one request. HttpClient only runs and destroys them on the main thread,
    // which already holds the GIL. Acquiring it again is cheap and keeps this code safe on its own.
    struct PyAsyncContext {
        py::object onSuccess;
        py::object onError;

        PyAsyncContext(py::object success, py::object error)
            : onSuccess(std::move(success)), onError(std::move(error)) {}

        ~PyAsyncContext() {
            // Destructors are noexcept: an exception leaving this one would terminate the program
            try {
                py::gil_scoped_acquire acquire;
                onSuccess = py::object();
                onError = py::object();
            } catch (const std::exception& e) {
                std::cerr << "[HttpClient] Error while releasing Python callbacks: " << e.what() << std::endl;
            }
        }
    };

    // Calls a Python function from C++ code that cannot handle Python exceptions
    template <typename Argument>
    void CallPython(const py::object& callback, const Argument& argument) {
        try {
            py::gil_scoped_acquire acquire;
            callback(argument);
        } catch (const py::error_already_set& e) {
            std::cerr << "[Python Async Error] " << e.what() << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "[C++ Async Error] " << e.what() << std::endl;
        }
    }

    HttpClient::SuccessCallback MakeSuccessCallback(std::shared_ptr<PyAsyncContext> ctx) {
        return [ctx](const HttpResponse& response) {
            if (!ctx->onSuccess.is_none()) CallPython(ctx->onSuccess, response);
        };
    }

    HttpClient::ErrorCallback MakeErrorCallback(std::shared_ptr<PyAsyncContext> ctx, const std::string& method) {
        return [ctx, method](const std::string& error) {
            if (!ctx->onError.is_none()) CallPython(ctx->onError, error);
            else std::cerr << "[HttpClient] " << method << " Error: " << error << std::endl;
        };
    }

    std::unordered_map<std::string, std::string> ToHeaders(const py::dict& pyHeaders) {
        std::unordered_map<std::string, std::string> headers;
        for (auto item : pyHeaders) {
            headers[py::cast<std::string>(item.first)] = py::cast<std::string>(item.second);
        }
        return headers;
    }

    // Raises a Python ValueError
    void CheckTimeout(float timeout) {
        if (!std::isfinite(timeout) || timeout <= 0.0f) {
            throw py::value_error("timeout must be a positive number of seconds");
        }
    }
}

void BindNetwork(py::module_& m) {
    py::class_<HttpResponse>(m, "HttpResponse")
        .def_readonly("status_code", &HttpResponse::statusCode)
        .def_readonly("body", &HttpResponse::body);

    py::class_<HttpClient>(m, "HttpClient")
        .def_static("get", [](const std::string& url, py::dict pyHeaders, py::object onSuccess, py::object onError, float timeout) {
            CheckTimeout(timeout);
            try {
                auto ctx = std::make_shared<PyAsyncContext>(onSuccess, onError);
                HttpClient::Get(url, ToHeaders(pyHeaders), MakeSuccessCallback(ctx), MakeErrorCallback(ctx, "GET"), timeout);
            } catch (const std::exception& e) { std::cerr << "[HttpClient] Fatal Sync Error in GET: " << e.what() << std::endl; }
        }, py::arg("url"), py::arg("headers") = py::dict(), py::arg("on_success") = py::none(), py::arg("on_error") = py::none(), py::arg("timeout") = HttpClient::DEFAULT_TIMEOUT)

        .def_static("post", [](const std::string& url, py::dict pyHeaders, const std::string& body, py::object onSuccess, py::object onError, float timeout) {
            CheckTimeout(timeout);
            try {
                auto ctx = std::make_shared<PyAsyncContext>(onSuccess, onError);
                HttpClient::Post(url, ToHeaders(pyHeaders), body, MakeSuccessCallback(ctx), MakeErrorCallback(ctx, "POST"), timeout);
            } catch (const std::exception& e) { std::cerr << "[HttpClient] Fatal Sync Error in POST: " << e.what() << std::endl; }
        }, py::arg("url"), py::arg("headers") = py::dict(), py::arg("body") = "", py::arg("on_success") = py::none(), py::arg("on_error") = py::none(), py::arg("timeout") = HttpClient::DEFAULT_TIMEOUT);
}
