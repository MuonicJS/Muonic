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

    // En Gecko moderno, InitWindow está en nsIWebBrowser (2 argumentos)
    nsresult rv = webBrowser->InitWindow((void*)window, nullptr);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló InitWindow de Gecko" << std::endl;
        return;
    }

    // Establecer posición y tamaño (reemplaza a los argumentos de InitWindow)
    baseWindow->SetPosition(0, 0);
    baseWindow->SetSize(1024, 768);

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
