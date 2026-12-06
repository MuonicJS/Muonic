/* Muonic.js — arranque sin decoraciones.
 *
 * Gecko crea la ventana inicial desde toolkit.defaultChromeURI antes de que
 * cualquier script pueda decidir el estilo de bordes. Cuando muonic.json
 * declara "frame": false, src/main.cpp apunta ese pref a bootstrap.xhtml y
 * este script abre la ventana real con titlebar=no; la ventana bootstrap es
 * invisible (1x1, hidechrome) y se cierra de inmediato.
 */

(function () {
  "use strict";

  function env(name, fallback) {
    try {
      const s = Components.classes["@mozilla.org/process/environment;1"]
                          .getService(Components.interfaces.nsIEnvironment);
      const v = s.get(name);
      return (v === null || v === undefined || v === "") ? fallback : v;
    } catch (e) {
      return fallback;
    }
  }

  window.addEventListener("load", function () {
    try {
      const width = parseInt(env("MUONIC_WIN_WIDTH", "1024"), 10);
      const height = parseInt(env("MUONIC_WIN_HEIGHT", "768"), 10);
      const features = "chrome,titlebar=no,width=" +
                       (width > 0 ? width : 1024) +
                       ",height=" + (height > 0 ? height : 768);

      dump("[MuonicJS] Abriendo ventana sin bordes: " + features + "\n");
      window.openDialog("chrome://muonic/content/window.xhtml",
                        "muonic:main", features);
      window.close();
    } catch (e) {
      dump("[MuonicJS FATAL ERROR] bootstrap: " + e + "\n");
    }
  });
})();
