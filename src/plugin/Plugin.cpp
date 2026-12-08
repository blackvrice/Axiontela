#include <axiontela/plugin/Plugin.hpp>

#include <format>

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE {

Result<LoadedPlugin> loadPlugin(const std::filesystem::path& path, u32 expectedApiVersion) {
    auto lib = DynamicLibrary::open(path);
    if (!lib) {
        return std::unexpected(lib.error());
    }
    auto describe = lib->function<PluginDescriptorFn>(kPluginDescriptorSymbol);
    if (!describe) {
        return makeError(ErrorCode::ValidationFailed, "not an Axiontela plugin (missing descriptor)",
                         path.generic_string());
    }
    const PluginDescriptor* d = (*describe)();
    if (d == nullptr) {
        return makeError(ErrorCode::ValidationFailed, "plugin returned no descriptor", path.generic_string());
    }
    if (d->abiVersion != kPluginAbiVersion) {
        return makeError(ErrorCode::VersionMismatch,
                         std::format("plugin descriptor ABI {} (host expects {})", d->abiVersion, kPluginAbiVersion),
                         path.generic_string());
    }
    if (d->apiVersion != expectedApiVersion) {
        return makeError(ErrorCode::VersionMismatch,
                         std::format("plugin API {} (host expects {})", d->apiVersion, expectedApiVersion),
                         path.generic_string());
    }
    LoadedPlugin p;
    p.name = d->name != nullptr ? d->name : "";
    p.version = d->version != nullptr ? d->version : "";
    p.apiVersion = d->apiVersion;
    p.library = std::move(*lib);
    return p;
}

} // namespace axiontela
