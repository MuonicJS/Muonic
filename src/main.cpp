#include "mozilla/Bootstrap.h"
#include <dlfcn.h>
#include <unistd.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

using namespace mozilla;

// Carga las librerías en el orden exacto de dependentlibs.list (como hace Firefox)
static void* LoadGeckoLibs(const char* geckoBinDir) {
    char listPath[PATH_MAX];
    snprintf(listPath, sizeof(listPath), "%s/dependentlibs.list", geckoBinDir);

    FILE* fp = fopen(listPath, "r");
    if (!fp) {
        fprintf(stderr, "Aviso: No se pudo abrir %s. Cargando libxul directamente.\n", listPath);
    } else {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            // Quitar salto de línea (\r o \n)
            line[strcspn(line, "\r\n")] = '\0';
            if (line[0] == '\0') continue;

            char libPath[PATH_MAX];
            snprintf(libPath, sizeof(libPath), "%s/%s", geckoBinDir, line);

            void* handle = dlopen(libPath, RTLD_NOW | RTLD_GLOBAL);
            if (!handle) {
                fprintf(stderr, "Error cargando %s: %s\n", libPath, dlerror());
                fclose(fp);
                return nullptr;
            }
        }
        fclose(fp);
    }

    // Finalmente, cargar libxul.so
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

    // 1. Resolver carpeta vendor/gecko/bin
    char geckoBinDir[PATH_MAX];
    snprintf(geckoBinDir, sizeof(geckoBinDir), "%s/../vendor/gecko/bin", exePath);
    if (access(geckoBinDir, F_OK) == -1) {
        snprintf(geckoBinDir, sizeof(geckoBinDir), "./vendor/gecko/bin");
    }

    // 2. Precargar dependentlibs.list + libxul.so en orden
    void* libxul = LoadGeckoLibs(geckoBinDir);
    if (!libxul) {
        return 1;
    }

    // 3. Obtener XRE_GetBootstrap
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

    // 4. Ruta al archivo application.ini
    char appIniPath[PATH_MAX];
    snprintf(appIniPath, sizeof(appIniPath), "%s/../app/application.ini", exePath);
    if (access(appIniPath, F_OK) == -1) {
        snprintf(appIniPath, sizeof(appIniPath), "./app/application.ini");
    }

    BootstrapConfig config{};
    config.appDataPath = appIniPath;

    // 5. Arrancar Gecko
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
