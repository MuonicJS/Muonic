/* Muonic.js — shell window bootstrap.
 *
 * Se carga como script externo desde el documento chrome:// porque Gecko 161
 * bloquea el JavaScript en línea en documentos privilegiados (CSP).
 */

(function () {
  "use strict";

  function log(message) {
    dump("[MuonicJS] " + message + "\n");
  }

  function getEnv(name, fallback) {
    try {
      const env = Components.classes["@mozilla.org/process/environment;1"]
                            .getService(Components.interfaces.nsIEnvironment);
      const value = env.get(name);
      return (value === null || value === undefined || value === "")
        ? fallback
        : value;
    } catch (e) {
      return fallback;
    }
  }

  /* Aplica título, tamaño y bordes leídos de muonic.json (exportados por
   * src/main.cpp). Se ejecuta tanto al parsear el documento como en "load":
   * la primera pasada intenta influir en la creación nativa de la ventana y
   * la segunda cubre ventanas ya creadas. */
  function applyWindowConfig() {
    const root = document.documentElement;

    const title = getEnv("MUONIC_WIN_TITLE", "Muonic.js");
    root.setAttribute("title", title);
    try {
      window.title = title;
    } catch (e) {
      /* Algunas versiones de Gecko no exponen window.title en XUL. */
    }

    const width = parseInt(getEnv("MUONIC_WIN_WIDTH", ""), 10);
    const height = parseInt(getEnv("MUONIC_WIN_HEIGHT", ""), 10);
    if (Number.isInteger(width) && width > 0 &&
        Number.isInteger(height) && height > 0) {
      root.setAttribute("width", String(width));
      root.setAttribute("height", String(height));
      try {
        window.resizeTo(width, height);
      } catch (e) {
        log("resizeTo no disponible: " + e);
      }
    }

    const frame = getEnv("MUONIC_WIN_FRAME", "true");
    if (frame === "false" || frame === "0") {
      root.setAttribute("hidechrome", "true");
    } else {
      root.removeAttribute("hidechrome");
    }
  }

  /* Mapea el directorio de la app como resource://muonic-app/. La barra final
   * es obligatoria: sin ella Gecko trata la sustitución como un archivo y
   * concatena el nombre de entrada directamente al.path. */
  function getAppURL() {
    const appDir = getEnv("MUONIC_APP_DIR", "");
    if (!appDir) return null;

    const entryFile = getEnv("MUONIC_ENTRY_FILE", "index.html") || "index.html";

    const ioService = Components.classes["@mozilla.org/network/io-service;1"]
                                .getService(Components.interfaces.nsIIOService);

    const dirFile = Components.classes["@mozilla.org/file/local;1"]
                              .createInstance(Components.interfaces.nsIFile);
    dirFile.initWithPath(appDir);
    const dirURI = ioService.newFileURI(dirFile);
    const baseURI = ioService.newURI(dirURI.spec.replace(/\/?$/, "/"), null, null);

    const resHandler = ioService.getProtocolHandler("resource")
                                .QueryInterface(Components.interfaces.nsIResProtocolHandler);
    resHandler.setSubstitution("muonic-app", baseURI);

    const relative = entryFile.split("/").map(encodeURIComponent).join("/");
    return "resource://muonic-app/" + relative;
  }

  function getWelcomeURL() {
    let url = "chrome://muonic/content/welcome.html";
    const binPath = getEnv("MUONIC_BIN_PATH", "");
    if (binPath) url += "?bin=" + encodeURIComponent(binPath);
    return url;
  }

  function loadContent() {
    const webview = document.getElementById("webview");
    if (!webview) {
      dump("[MuonicJS FATAL ERROR] No se encontró #webview\n");
      return;
    }

    const appURL = getAppURL();
    const url = appURL || getWelcomeURL();
    log("Cargando " + (appURL ? "app: " : "welcome: ") + url);
    webview.setAttribute("src", url);
  }

  /* Primera pasada: antes de que el wrapper nativo termine de crear la
   * ventana (importante para hidechrome y el tamaño inicial). */
  try {
    applyWindowConfig();
  } catch (e) {
    dump("[MuonicJS FATAL ERROR] " + e + "\n");
  }

  window.addEventListener("load", function () {
    try {
      applyWindowConfig();
      loadContent();
    } catch (e) {
      dump("[MuonicJS FATAL ERROR] " + e + "\n");
    }
  });
})();
