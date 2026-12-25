#pragma once

#include "IBuilder.hpp"

// Shared library for the Android project template.
class AndroidBuilder : public IBuilder {
    public:
        bool Configure(const std::string& buildDir, const std::string& engineRoot) override;
        bool Compile(const std::string& buildDir) override;
        
        std::string GetExecutableExtension() const override { return ".so"; }
        
        bool CopyDependencies(const std::filesystem::path& buildDir, const std::string& engineRoot, ScreenOrientation orientation) override;
};
