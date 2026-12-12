#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <WebView2Bridge/WebView2ResourceProvider.h>
#include <WebView2Bridge/WebView2UserDataFolder.h>

#if defined(MCX_EMBEDDED_WEBUI) && MCX_EMBEDDED_WEBUI
#include <McxWebUIAssets.h>
#include <McxWebUIAssetPaths.h>
#endif

#include <cstdint>
#include <optional>

#if JUCE_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace abdmcx::editor_webview
{

inline bool isDevServerReachable(const juce::URL& url)
{
    const auto opts = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                          .withHttpRequestCmd("HEAD")
                          .withConnectionTimeoutMs(200)
                          .withNumRedirectsToFollow(0);
    auto stream = url.createInputStream(opts);
    if (stream == nullptr) return false;
    if (auto* webStream = dynamic_cast<juce::WebInputStream*>(stream.get()))
        return webStream->getStatusCode() == 200;
    return true;
}

inline juce::String resolveInitialUrl()
{
    const auto envUrl = juce::SystemStats::getEnvironmentVariable("ABDMCX0X_DEV_URL", "").trim();
    if (envUrl.isNotEmpty() && envUrl != "0" && !envUrl.equalsIgnoreCase("off"))
        return envUrl;
    const juce::URL viteUrl("http://localhost:5330");
    if (isDevServerReachable(viteUrl))
        return "http://localhost:5330";
    // Empty => JuceWebView2Component uses JUCE ResourceProvider root (WebUI/dist offline)
    return {};
}

inline juce::File locateWebUiRoot()
{
    const auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    if (exeDir.getChildFile("WebUI").getChildFile("dist").isDirectory())
        return exeDir.getChildFile("WebUI");
#if JUCE_DEBUG
    // S11.5: las rutas del repositorio (y el CWD de la maquina de desarrollo) solo
    // valen en Debug; en Release el payload es el que acompana al ejecutable.
#ifdef ABDMCX0X_PROJECT_DIR
    const juce::File projWebUi = juce::File(ABDMCX0X_PROJECT_DIR).getChildFile("WebUI");
    if (projWebUi.isDirectory()) return projWebUi;
#endif
    const auto cwdWebUi = juce::File::getCurrentWorkingDirectory().getChildFile("WebUI");
    if (cwdWebUi.isDirectory()) return cwdWebUi;
#endif
    return exeDir.getChildFile("WebUI");
}

// T7.2b: lo que NUNCA se embebe. `banks/` son los bancos de usuario (8,1 GB en
// el arbol de desarrollo): viven en el payload que acompana al ejecutable.
inline bool isDiskOnlyAssetPath(const juce::String& path)
{
    return path == "banks" || path.startsWith("banks/") || path.contains("/banks/");
}

#if defined(MCX_EMBEDDED_WEBUI) && MCX_EMBEDDED_WEBUI
// Catalogo que genera juce_add_binary_data (ABDMCX0X_WebUI) desde WebUI/dist
// sin `banks/`. Es la unica fuente de la UI en Release.
inline const abd::webview2::BinaryAssetsCatalog& embeddedWebUiCatalog()
{
    static const abd::webview2::BinaryAssetsCatalog catalog{
        McxWebUIAssets::namedResourceListSize,
        McxWebUIAssets::namedResourceList,
        McxWebUIAssets::originalFilenames,
        &McxWebUIAssets::getNamedResource,
        // Sin rutas, `/index.html` y `abdbank/index.html` colisionaban por basename.
        McxWebUIAssetPaths::paths
    };
    return catalog;
}
#endif

inline std::optional<juce::WebBrowserComponent::Resource> mcxResourceProvider(const juce::String& url)
{
    const juce::String decodedPath = abd::webview2::normalizeResourcePath(url);
    if (decodedPath == "juce/juce.js" || decodedPath.endsWith("/juce.js"))
        return std::nullopt;

    const juce::File webUiDir = locateWebUiRoot();

#if JUCE_DEBUG
    // Desarrollo: manda el arbol de fuentes; el bundle embebido es el respaldo.
    if (auto res = abd::webview2::resolveLocalDiskAsset(decodedPath, webUiDir))
        return res;
#endif

    // Bancos de usuario: disco tambien en Release (no se embeben).
    if (isDiskOnlyAssetPath(decodedPath))
        if (auto res = abd::webview2::resolveLocalDiskAsset(decodedPath, webUiDir))
            return res;

#if defined(MCX_EMBEDDED_WEBUI) && MCX_EMBEDDED_WEBUI
    // S11.6: en Release la UI sale SOLO del binario; un fallo de empaquetado
    // no se enmascara con el payload en disco.
    if (auto embedded = abd::webview2::resolveEmbeddedAsset(decodedPath, embeddedWebUiCatalog()))
        return embedded;
#endif

    if (auto sharedRes = abd::webview2::resolveSharedAssetFile(decodedPath))
        return sharedRes;
    return std::nullopt;
}

} // namespace abdmcx::editor_webview
