#include "nsXPCOM.h"
#include "nsXULAppAPI.h"
#include "nsIAppShellService.h"
#include "nsIAppWindow.h"
#include "nsIBaseWindow.h"
#include "nsIWebBrowserChrome.h"
#include "nsComponentManagerUtils.h"
#include "nsServiceManagerUtils.h"
#include "nsIFile.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsString.h"
#include <iostream>
#include <filesystem> // <-- NUEVO INCLUDE

int main(int argc, char *argv[]) {
    nsresult rv;

    // 1. Convertir la ruta relativa a ABSOLUTA (NS_NewNativeLocalFile no acepta "./")
    std::filesystem::path absGrePath = std::filesystem::weakly_canonical("./vendor/gecko/bin");
    
    nsCOMPtr<nsIFile> greDir;
    rv = NS_NewNativeLocalFile(nsCString(absGrePath.c_str()), getter_AddRefs(greDir));
    if (NS_FAILED(rv) || !greDir) {
        std::cerr << "Error: No se pudo resolver el directorio GRE en: " << absGrePath << std::endl;
        return 1;
    }

    // 2. Registrar omni.ja (solo si existe)
    nsCOMPtr<nsIFile> greOmni;
    greDir->Clone(getter_AddRefs(greOmni));
    if (greOmni) {
        greOmni->AppendNative(nsCString("omni.ja"));
        bool exists = false;
        if (NS_SUCCEEDED(greOmni->Exists(&exists)) && exists) {
            XRE_InitOmnijar(greOmni, nullptr);
            std::cout << "omni.ja cargado exitosamente." << std::endl;
        } else {
            std::cerr << "Aviso: No se encontró omni.ja en " << absGrePath << std::endl;
        }
    }

    // 3. Inicializar línea de comandos y XPCOM
    XRE_InitCommandLine(argc, argv);

    rv = NS_InitXPCOM(nullptr, greDir, nullptr);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: No se pudo inicializar XPCOM (rv = 0x"
                  << std::hex << static_cast<uint32_t>(rv) << ")" << std::endl;
        return 1;
    }

    {
        // 4. Obtener AppShellService
        nsCOMPtr<nsIAppShellService> appShellService =
            do_GetService("@mozilla.org/appshell/appShellService;1", &rv);
        if (NS_FAILED(rv) || !appShellService) {
            std::cerr << "Error: No se pudo obtener nsIAppShellService (rv = 0x"
                      << std::hex << static_cast<uint32_t>(rv) << ")" << std::endl;
            XRE_DeinitCommandLine();
            NS_ShutdownXPCOM(nullptr);
            return 1;
        }

        // 5. Crear la URI
        nsCOMPtr<nsIURI> uri;
        rv = NS_NewURI(getter_AddRefs(uri), "https://example.com");
        if (NS_FAILED(rv)) {
            std::cerr << "Error: No se pudo crear nsIURI." << std::endl;
            XRE_DeinitCommandLine();
            NS_ShutdownXPCOM(nullptr);
            return 1;
        }

        // 6. Crear la ventana de nivel superior
        nsCOMPtr<nsIAppWindow> appWindow;
        rv = appShellService->CreateTopLevelWindow(
            nullptr,
            uri,
            nsIWebBrowserChrome::CHROME_ALL,
            1024,
            768,
            getter_AddRefs(appWindow)
        );
        if (NS_FAILED(rv) || !appWindow) {
            std::cerr << "Error: Falló CreateTopLevelWindow (rv = 0x"
                      << std::hex << static_cast<uint32_t>(rv) << ")" << std::endl;
            XRE_DeinitCommandLine();
            NS_ShutdownXPCOM(nullptr);
            return 1;
        }

        // 7. Hacer visible la ventana
        nsCOMPtr<nsIBaseWindow> baseWindow = do_QueryInterface(appWindow);
        if (baseWindow) {
            baseWindow->SetVisibility(true);
        }

        std::cout << "Cargando https://example.com en Gecko..." << std::endl;

        // 8. Ejecutar el bucle de eventos nativo de Gecko
        XRE_RunAppShell();
    } 

    std::cout << "Cerrando MuonicJS..." << std::endl;
    XRE_DeinitCommandLine();
    NS_ShutdownXPCOM(nullptr);
    return 0;
}
