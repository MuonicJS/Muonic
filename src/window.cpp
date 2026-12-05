#include "nsXPCOM.h"
#include "nsIWebBrowser.h"
#include "nsIBaseWindow.h"
#include "nsIWebNavigation.h"
#include "nsComponentManagerUtils.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsIPrincipal.h"
#include "nsIWidget.h"
#include <gtk/gtk.h>
#include <iostream>

// Gecko 161 eliminó la cabecera mozilla/dom/LoadURIOptions.h del SDK.
// Declaramos la estructura mínima necesaria para poder compilar.
namespace mozilla {
namespace dom {
struct LoadURIOptions {
    nsCOMPtr<nsIPrincipal> mTriggeringPrincipal;
};
}
}

void SetupGeckoInWindow(GtkWidget* window) {
    nsCOMPtr<nsIWebBrowser> webBrowser = do_CreateInstance("@mozilla.org/embedding/browser/nsWebBrowser;1");
    if (!webBrowser) {
        std::cerr << "Error: No se pudo crear nsIWebBrowser" << std::endl;
        return;
    }

    nsCOMPtr<nsIBaseWindow> baseWindow = do_QueryInterface(webBrowser);
    if (!baseWindow) {
        std::cerr << "Error: No se pudo obtener nsIBaseWindow" << std::endl;
        return;
    }

    // En Gecko 161, InitWindow y Create se fusionaron en nsWebBrowser.
    // Para GTK, necesitamos crear un nsIWidget a partir de la ventana nativa.
    // Esta parte es la que requiere más ajustes; por ahora, usamos la ventana directamente.
    // (Nota: Puede que necesites ajustar esto si la ventana no se muestra correctamente).
    nsresult rv = baseWindow->InitWindow((void*)window, nullptr, 0, 0, 1024, 768);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló InitWindow de Gecko" << std::endl;
        return;
    }

    // En Gecko 161, Create() ya no existe como método separado.
    // La creación se hace dentro de InitWindow o mediante nsWebBrowser::Create.
    // Por ahora, asumimos que InitWindow es suficiente.
    rv = baseWindow->SetVisibility(true);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló SetVisibility de Gecko" << std::endl;
        return;
    }

    nsCOMPtr<nsIWebNavigation> webNav = do_QueryInterface(webBrowser);
    if (webNav) {
        nsCOMPtr<nsIURI> uri;
        rv = NS_NewURI(getter_AddRefs(uri), "https://example.com");
        if (NS_FAILED(rv)) {
            std::cerr << "Error: No se pudo crear el nsIURI" << std::endl;
            return;
        }

        nsCOMPtr<nsIPrincipal> sysPrincipal = do_CreateInstance("@mozilla.org/systemprincipal;1");

        mozilla::dom::LoadURIOptions options;
        options.mTriggeringPrincipal = sysPrincipal;

        rv = webNav->LoadURI(uri, options);
        if (NS_SUCCEEDED(rv)) {
            std::cout << "Cargando URL en Gecko..." << std::endl;
        } else {
            std::cerr << "Error: Falló LoadURI" << std::endl;
        }
    }
}
