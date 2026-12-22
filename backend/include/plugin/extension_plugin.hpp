#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include "common/resource_tree.hpp"

namespace thesis {

class ITestExtensionPlugin {
public:
    virtual ~ITestExtensionPlugin() = default;
    virtual std::string pluginName() const = 0;
    virtual bool initialize(const nlohmann::json& node_config, ResourceTree& tree) = 0;
    virtual void pollRefresh(ResourceTree& tree) = 0;
    virtual void shutdown() = 0;
};

using CreateExtensionPluginFn = ITestExtensionPlugin* (*)();

}  // namespace thesis

#define THESIS_EXPORT_PLUGIN(PluginClass) \
    extern "C" ::thesis::ITestExtensionPlugin* create_test_extension_plugin() { \
        return new PluginClass(); \
    }
