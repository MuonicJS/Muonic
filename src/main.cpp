#include "mozilla/Bootstrap.h"
#include <dlfcn.h>
#include <unistd.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

using namespace mozilla;

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) {
        perror("readlink");
        return 1;
    }
    exePath[len] = '\0';

    // Obtener el directorio del ejecutable (quitando el nombre del binario)
    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

    // Construir la ruta a libxul.so (asumiendo que estamos en build/)
    char libxulPath[PATH_MAX];
    snprintf(libxulPath, sizeof(libxulPath), "%s/../vendor/gecko/bin/libxul.so", exePath);

    // 1. Cargar libxul.so
    void* libxul = dlopen(libxulPath, RTLD_NOW | RTLD_GLOBAL);
    if (!libxul) {
        // Intentar desde la raíz por si acaso
        snprintf(libxulPath, sizeof(libxulPath), "./vendor/gecko/bin/libxul.so");
        libxul = dlopen(libxulPath, RTLD_NOW | RTLD_GLOBAL);
        if (!libxul) {
            fprintf(stderr, "Error cargando libxul.so: %s\n", dlerror());
            return 1;
        }
    }

    // 2. Obtener XRE_GetBootstrap
    auto getBootstrap = reinterpret_cast<mozilla::GetBootstrapType>(dlsym(libxul, "XRE_GetBootstrap"));
    if (!getBootstrap) {
        fprintf(stderr, "Error: No se encontró XRE_GetBootstrap: %s\n", dlerror());
        dlclose(libxul);
        return 1;
    }

    Bootstrap::UniquePtr bootstrap;
    getBootstrap(bootstrap);
    if (!bootstrap) {
        fprintf(stderr, "Error: XRE_GetBootstrap devolvió nullptr.\n");
        dlclose(libxul);
        return 1;
    }

    // 3. Construir la ruta al directorio de la app (./app)
    char appDirPath[PATH_MAX];
    snprintf(appDirPath, sizeof(appDirPath), "%s/../app", exePath);
    
    // Verificar si existe, si no, usar la raíz
    if (access(appDirPath, F_OK) == -1) {
        snprintf(appDirPath, sizeof(appDirPath), "./app");
    }

    // 4. Configurar BootstrapConfig
    BootstrapConfig config{};
    config.appDataPath = appDirPath;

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
    dlclose(libxul);
    return exitCode;
}
