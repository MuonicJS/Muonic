#include "mozilla/Bootstrap.h"
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <string>

using namespace mozilla;

int main(int argc, char* argv[]) {
    std::error_code ec;
    std::filesystem::path exeDir = std::filesystem::canonical("/proc/self/exe", ec).parent_path();
    
    // 1. Localizar libxul.so
    std::filesystem::path libxulPath = std::filesystem::weakly_canonical(exeDir / "../vendor/gecko/bin/libxul.so", ec);
    if (!std::filesystem::exists(libxulPath, ec)) {
        libxulPath = std::filesystem::weakly_canonical("./vendor/gecko/bin/libxul.so", ec);
    }

    // 2. Cargar libxul.so
    void* libxul = dlopen(libxulPath.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!libxul) {
        std::cerr << "Error cargando libxul.so (" << libxulPath << "): " << dlerror() << std::endl;
        return 1;
    }

    // 3. Obtener XRE_GetBootstrap (usando el typedef de la cabecera, no uno propio)
    auto getBootstrap = reinterpret_cast<mozilla::GetBootstrapType>(dlsym(libxul, "XRE_GetBootstrap"));
    if (!getBootstrap) {
        std::cerr << "Error: No se encontró XRE_GetBootstrap: " << dlerror() << std::endl;
        dlclose(libxul);
        return 1;
    }

    Bootstrap::UniquePtr bootstrap;
    getBootstrap(bootstrap);
    if (!bootstrap) {
        std::cerr << "Error: XRE_GetBootstrap devolvió nullptr." << std::endl;
        dlclose(libxul);
        return 1;
    }

    // 4. Localizar el DIRECTORIO de la app (donde vive application.ini)
    std::filesystem::path appDirPath = std::filesystem::weakly_canonical(exeDir / "../app", ec);
    if (!std::filesystem::exists(appDirPath, ec)) {
        appDirPath = std::filesystem::weakly_canonical("./app", ec);
    }
    std::string appDirStr = appDirPath.string();

    // 5. Configurar BootstrapConfig (solo tiene appDataPath)
    BootstrapConfig config{};
    config.appDataPath = appDirStr.c_str();

    // 6. Arrancar Gecko
    bootstrap->NS_LogInit();
    
    // Si no hay argumentos, le pasamos una URL por defecto
    if (argc == 1) {
        std::string defaultUrl = "https://example.com";
        char* newArgv[] = { argv[0], const_cast<char*>(defaultUrl.c_str()), nullptr };
        return bootstrap->XRE_main(2, newArgv, config);
    }

    int exitCode = bootstrap->XRE_main(argc, argv, config);
    bootstrap->NS_LogTerm();

    bootstrap.reset();
    dlclose(libxul);
    return exitCode;
}
