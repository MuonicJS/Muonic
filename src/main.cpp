#include "mozilla/Bootstrap.h"
#include <dlfcn.h>
#include <unistd.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// Símbolos que libxul.so espera del ejecutable anfitrión (mozglue)
extern "C" {
__attribute__((used, visibility("default"))) void* moz_xmalloc(size_t size) {
    void* p = malloc(size ? size : 1);
    if (!p) abort();
    return p;
}
__attribute__((used, visibility("default"))) void* moz_xcalloc(size_t nmemb, size_t size) {
    void* p = calloc(nmemb ? nmemb : 1, size ? size : 1);
    if (!p) abort();
    return p;
}
__attribute__((used, visibility("default"))) void* moz_xrealloc(void* ptr, size_t size) {
    void* p = realloc(ptr, size ? size : 1);
    if (!p) abort();
    return p;
}
__attribute__((used, visibility("default"))) void moz_xfree(void* ptr) {
    free(ptr);
}
__attribute__((used, visibility("default"))) char* moz_xstrdup(const char* str) {
    char* p = strdup(str);
    if (!p) abort();
    return p;
}
__attribute__((used, visibility("default"))) char* moz_xstrndup(const char* str, size_t n) {
    char* p = strndup(str, n);
    if (!p) abort();
    return p;
}
}

using namespace mozilla;

static void* LoadGeckoLibs(const char* geckoBinDir) {
    // Precargar las librerías base presentes en vendor/gecko/bin antes de libxul.so
    const char* baseLibs[] = {
        "libnspr4.so",
        "libplc4.so",
        "libplds4.so",
        "libnssutil3.so",
        "libnss3.so",
        "libsmime3.so",
        "libssl3.so",
        "libmozsqlite3.so",
        "liblgpllibs.so",
        "libmozgtk.so",
        "libmozwayland.so",
        "libmozsandbox.so",
        nullptr
    };

    for (int i = 0; baseLibs[i] != nullptr; ++i) {
        char libPath[PATH_MAX];
        snprintf(libPath, sizeof(libPath), "%s/%s", geckoBinDir, baseLibs[i]);
        if (access(libPath, F_OK) == 0) {
            void* handle = dlopen(libPath, RTLD_NOW | RTLD_GLOBAL);
            if (!handle) {
                fprintf(stderr, "Error cargando %s: %s\n", libPath, dlerror());
                return nullptr;
            }
        }
    }

    char libxulPath[PATH_MAX];
    snprintf(libxulPath, sizeof(libxulPath), "%s/libxul.so", geckoBinDir);
    
    void* libxulHandle = dlopen(libxulPath, RTLD_NOW | RTLD_GLOBAL);
    if (!libxulHandle) {
        fprintf(stderr, "Error cargando libxul.so: %s\n", dlerror());
        return nullptr;
    }

    return libxulHandle;
}

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) {
        perror("readlink");
        return 1;
    }
    exePath[len] = '\0';

    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

    char geckoBinDir[PATH_MAX];
    snprintf(geckoBinDir, sizeof(geckoBinDir), "%s/../vendor/gecko/bin", exePath);
    if (access(geckoBinDir, F_OK) == -1) {
        snprintf(geckoBinDir, sizeof(geckoBinDir), "./vendor/gecko/bin");
    }

    void* libxul = LoadGeckoLibs(geckoBinDir);
    if (!libxul) {
        return 1;
    }

    auto getBootstrap = reinterpret_cast<mozilla::GetBootstrapType>(dlsym(libxul, "XRE_GetBootstrap"));
    if (!getBootstrap) {
        fprintf(stderr, "Error: No se encontró XRE_GetBootstrap: %s\n", dlerror());
        return 1;
    }

    Bootstrap::UniquePtr bootstrap;
    getBootstrap(bootstrap);
    if (!bootstrap) {
        fprintf(stderr, "Error: XRE_GetBootstrap devolvió nullptr.\n");
        return 1;
    }

    char appIniPath[PATH_MAX];
    snprintf(appIniPath, sizeof(appIniPath), "%s/../app/application.ini", exePath);
    if (access(appIniPath, F_OK) == -1) {
        snprintf(appIniPath, sizeof(appIniPath), "./app/application.ini");
    }

    BootstrapConfig config{};
    config.appDataPath = appIniPath;

    bootstrap->NS_LogInit();

    int exitCode;
    if (argc == 1) {
        char* newArgv[] = { argv[0], (char*)"https://example.com", nullptr };
        exitCode = bootstrap->XRE_main(2, newArgv, config);
    } else {
        exitCode = bootstrap->XRE_main(argc, argv, config);
    }

    bootstrap->NS_LogTerm();
    bootstrap.reset();
    return exitCode;
}
