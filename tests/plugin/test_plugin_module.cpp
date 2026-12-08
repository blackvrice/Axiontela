// AxiontelaTestsPlugin 이 불러오는 테스트 플러그인.
#include <axiontela/plugin/Plugin.hpp>

AXIONTELA_PLUGIN_EXPORT const axiontela::PluginDescriptor* axiontela_plugin_descriptor() {
    static const axiontela::PluginDescriptor descriptor{axiontela::kPluginAbiVersion, 7, "test-plugin", "1.2.3"};
    return &descriptor;
}

AXIONTELA_PLUGIN_EXPORT int axiontela_test_add(int a, int b) {
    return a + b;
}
