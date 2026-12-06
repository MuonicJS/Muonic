/* Muonic.js — shell window bootstrap + puente IPC.
 *
 * Se carga como script externo desde el documento chrome:// porque Gecko 161
 * bloquea el JavaScript en línea en documentos privilegiados (CSP).
 */

(function () {
  "use strict";

  const Cc = Components.classes;
  const Ci = Components.interfaces;
  const Cu = Components.utils;

  function log(message) {
    dump("[MuonicJS] " + message + "\n");
  }

  function getEnv(name, fallback) {
    try {
      const env = Cc["@mozilla.org/process/environment;1"]
                    .getService(Ci.nsIEnvironment);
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
   * concatena el nombre de entrada directamente al path. */
  function getAppURL() {
    const appDir = getEnv("MUONIC_APP_DIR", "");
    if (!appDir) return null;

    const entryFile = getEnv("MUONIC_ENTRY_FILE", "index.html") || "index.html";

    const ioService = Cc["@mozilla.org/network/io-service;1"]
                        .getService(Ci.nsIIOService);

    const dirFile = Cc["@mozilla.org/file/local;1"]
                      .createInstance(Ci.nsIFile);
    dirFile.initWithPath(appDir);
    const dirURI = ioService.newFileURI(dirFile);
    const baseURI = ioService.newURI(dirURI.spec.replace(/\/?$/, "/"), null, null);

    const resHandler = ioService.getProtocolHandler("resource")
                                .QueryInterface(Ci.nsIResProtocolHandler);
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

    const externalURL = getEnv("MUONIC_LOAD_URL", "");
    const appURL = getAppURL();
    const url = externalURL || appURL || getWelcomeURL();
    log("Cargando " + (externalURL ? "URL: " : (appURL ? "app: " : "welcome: ")) + url);
    webview.setAttribute("src", url);
  }

  /* ------------------------------------------------------------------ *
   * Puente IPC: cliente Unix Domain Socket en el proceso de chrome y
   * window.muonic inyectado en la página (ipcRenderer.invoke style).
   * ------------------------------------------------------------------ */

  let ipcOutput = null;
  let ipcBuffer = "";
  let nextRequestId = 1;
  const pendingRequests = new Map();

  function handleIpcResponse(line) {
    let response;
    try {
      response = JSON.parse(line);
    } catch (e) {
      log("IPC respuesta no válida: " + line);
      return;
    }

    const pending = pendingRequests.get(response.id);
    if (!pending) return;
    pendingRequests.delete(response.id);

    if (response.ok) {
      pending.resolve(response.result);
    } else {
      pending.reject(response.error || "IPC request failed");
    }
  }

  function initIpc() {
    const socketPath = getEnv("MUONIC_IPC_SOCKET", "");
    if (!socketPath) {
      log("IPC deshabilitado: MUONIC_IPC_SOCKET no definido");
      return;
    }

    try {
      const socketFile = Cc["@mozilla.org/file/local;1"]
                           .createInstance(Ci.nsIFile);
      socketFile.initWithPath(socketPath);

      const transport = Cc["@mozilla.org/network/socket-transport-service;1"]
                          .getService(Ci.nsISocketTransportService)
                          .createUnixDomainTransport(socketFile);

      ipcOutput = transport.openOutputStream(0, -1, 0);
      const input = transport.openInputStream(0, -1, 0);

      const pump = Cc["@mozilla.org/network/input-stream-pump;1"]
                     .createInstance(Ci.nsIInputStreamPump);
      pump.init(input, 0, 0, true);

      const listener = {
        onStartRequest: function () {},
        onStopRequest: function () {
          ipcOutput = null;
          const error = new Error("IPC desconectado");
          for (const pending of pendingRequests.values()) pending.reject(error);
          pendingRequests.clear();
        },
        onDataAvailable: function (request, stream, offset, count) {
          const scriptable = Cc["@mozilla.org/scriptableinputstream;1"]
                               .createInstance(Ci.nsIScriptableInputStream);
          scriptable.init(stream);
          ipcBuffer += scriptable.read(count);

          let newline;
          while ((newline = ipcBuffer.indexOf("\n")) >= 0) {
            const line = ipcBuffer.slice(0, newline);
            ipcBuffer = ipcBuffer.slice(newline + 1);
            if (line.trim()) handleIpcResponse(line);
          }
        },
        QueryInterface: ChromeUtils.generateQI([
          "nsIRequestObserver", "nsIStreamListener"
        ])
      };

      pump.asyncRead(listener, null);
      log("IPC conectado: " + socketPath);
    } catch (e) {
      ipcOutput = null;
      log("IPC init error: " + e);
    }
  }

  /* Promesa en el ámbito privilegiado; el bridge y las APIs nativas la usan
   * por igual. */
  function sendIpcRequest(channel, data) {
    return new Promise(function (resolve, reject) {
      if (!ipcOutput) {
        reject(new Error("IPC no conectado"));
        return;
      }

      const id = nextRequestId++;
      pendingRequests.set(id, { resolve, reject });

      try {
        const payloadData = (data === undefined || data === null)
          ? ""
          : (typeof data === "string" ? data : JSON.stringify(data));
        const payload = JSON.stringify({ id, channel, data: payloadData }) + "\n";
        ipcOutput.write(payload, payload.length);
        ipcOutput.flush();
      } catch (e) {
        pendingRequests.delete(id);
        reject(e);
      }
    });
  }

  /* La promesa se crea en el ámbito de la página; los valores cruzan la
   * barrera Xray con Cu.cloneInto. */
  function invokeFromContent(scope) {
    return function (channel, data) {
      return new scope.Promise(function (resolve, reject) {
        sendIpcRequest(channel, data).then(function (result) {
          try {
            resolve(Cu.cloneInto(result, scope));
          } catch (e) {
            reject(new scope.Error(String(e)));
          }
        }, function (error) {
          reject(new scope.Error(String(error)));
        });
      });
    };
  }

  /* Igual que invoke, pero para canales con nombre fijo. mapper convierte los
   * argumentos de la página en el campo `data` del protocolo. */
  function exportNative(scope, target, name, channel, mapper) {
    Cu.exportFunction(function () {
      const args = Array.from(arguments);
      const data = mapper ? mapper(args) : (args.length ? args[0] : "");
      return new scope.Promise(function (resolve, reject) {
        sendIpcRequest(channel, data).then(function (result) {
          try {
            resolve(Cu.cloneInto(result, scope));
          } catch (e) {
            reject(new scope.Error(String(e)));
          }
        }, function (error) {
          reject(new scope.Error(String(error)));
        });
      });
    }, target, { defineAs: name });
  }

  /* Modo contextIsolation: el objeto de la página se construye solo desde lo
   * que el preload.js de Node expuso con contextBridge.exposeInMainWorld. */
  function buildExposedValue(scope, descriptor) {
    if (descriptor && typeof descriptor === "object" &&
        !Array.isArray(descriptor) &&
        typeof descriptor.__muonicFn === "number") {
      const id = descriptor.__muonicFn;
      return Cu.exportFunction(function () {
        const args = Array.from(arguments);
        return new scope.Promise(function (resolve, reject) {
          sendIpcRequest("muonic:preloadCall",
                         JSON.stringify([id, JSON.stringify(args)])).then(
            function (result) {
              try {
                resolve(Cu.cloneInto(result, scope));
              } catch (e) {
                reject(new scope.Error(String(e)));
              }
            },
            function (error) {
              reject(new scope.Error(String(error)));
            }
          );
        });
      }, scope);
    }

    if (Array.isArray(descriptor)) {
      const array = Cu.cloneInto([], scope);
      descriptor.forEach(function (value, index) {
        array[index] = buildExposedValue(scope, value);
      });
      return array;
    }

    if (descriptor && typeof descriptor === "object") {
      const object = Cu.cloneInto({}, scope);
      Object.keys(descriptor).forEach(function (key) {
        Object.defineProperty(object, key, {
          value: buildExposedValue(scope, descriptor[key]),
          enumerable: true,
          configurable: true,
          writable: false
        });
      });
      return object;
    }

    return descriptor;
  }

  let actionPollStarted = false;
  function startActionPolling() {
    if (actionPollStarted) return;
    actionPollStarted = true;
    setInterval(function () {
      sendIpcRequest("muonic:takeWindowAction", "").then(function (raw) {
        if (!raw) return;
        let action;
        try { action = JSON.parse(raw); } catch (e) { return; }
        switch (action.action) {
          case "setTitle":
            document.documentElement.setAttribute("title", String(action.value));
            try { window.title = String(action.value); } catch (e) { /* XUL */ }
            break;
          case "minimize": try { window.minimize(); } catch (e) { /* XUL */ } break;
          case "maximize": try { window.maximize(); } catch (e) { /* XUL */ } break;
          case "close": try { window.close(); } catch (e) { /* XUL */ } break;
          default: break;
        }
      }).catch(function () {});
    }, 200);
  }

  function injectPreloadBridge(scope) {
    let attempts = 0;
    function tryInject() {
      sendIpcRequest("muonic:preloadState", "").then(function (state) {
        if (!state && attempts++ < 150) {
          setTimeout(tryInject, 50);
          return;
        }
        if (state) {
          try {
            const exposed = JSON.parse(state);
            Object.keys(exposed).forEach(function (key) {
              Object.defineProperty(scope, key, {
                value: buildExposedValue(scope, exposed[key]),
                configurable: true,
                writable: false
              });
            });
            log("ContextBridge expuesto: " + Object.keys(exposed).join(","));
          } catch (e) {
            log("ContextBridge error: " + e);
          }
        }
        startActionPolling();
      }).catch(function () {
        startActionPolling();
      });
    }
    tryInject();
  }

  function injectBridge(webview) {
    let contentWindow;
    let scope;
    try {
      contentWindow = webview.contentWindow;
      if (!contentWindow || !contentWindow.document) return;
      // wrappedJSObject es el objeto real de la página; definir properties
      // sobre el Xray wrapper no las hace visibles desde el contenido.
      scope = contentWindow.wrappedJSObject || contentWindow;
      if (scope.__muonicBridgeInjected) return;
      scope.__muonicBridgeInjected = true;
    } catch (e) {
      return;
    }

    if (getEnv("MUONIC_PRELOAD", "")) {
      injectPreloadBridge(scope);
      return;
    }

    try {
      const api = Cu.cloneInto({}, scope);
      Cu.exportFunction(invokeFromContent(scope), api,
                        { defineAs: "invoke" });

      const windowApi = Cu.cloneInto({}, scope);
      Cu.exportFunction(function () {
        try { window.minimize(); } catch (e) { log("minimize: " + e); }
      }, windowApi, { defineAs: "minimize" });
      Cu.exportFunction(function () {
        try { window.maximize(); } catch (e) { log("maximize: " + e); }
      }, windowApi, { defineAs: "maximize" });
      Cu.exportFunction(function () {
        try { window.close(); } catch (e) { log("close: " + e); }
      }, windowApi, { defineAs: "close" });
      Cu.exportFunction(function (title) {
        const value = String(title);
        document.documentElement.setAttribute("title", value);
        try { window.title = value; } catch (e) { /* XUL sin window.title */ }
      }, windowApi, { defineAs: "setTitle" });

      Object.defineProperty(api, "window", {
        value: windowApi,
        configurable: true,
        writable: false
      });

      const shellApi = Cu.cloneInto({}, scope);
      exportNative(scope, shellApi, "openExternal", "shell:openExternal",
                   args => String(args[0] || ""));

      const dialogApi = Cu.cloneInto({}, scope);
      exportNative(scope, dialogApi, "openFile", "dialog:openFile");
      exportNative(scope, dialogApi, "saveFile", "dialog:saveFile");

      const fsApi = Cu.cloneInto({}, scope);
      exportNative(scope, fsApi, "readText", "fs:readText",
                   args => String(args[0] || ""));
      exportNative(scope, fsApi, "writeText", "fs:writeText",
                   args => JSON.stringify([String(args[0] || ""),
                                           String(args[1] || "")]));

      for (const [name, ns] of [["shell", shellApi], ["dialog", dialogApi],
                                ["fs", fsApi]]) {
        Object.defineProperty(api, name, {
          value: ns,
          configurable: true,
          writable: false
        });
      }

      scope.muonic = api;

      if (getEnv("MUONIC_NODE_MODE", "")) startActionPolling();
      log("Puente inyectado en " + contentWindow.location.href);
    } catch (e) {
      log("IPC inject error: " + e);
    }
  }

  function attachBridge() {
    const webview = document.getElementById("webview");
    if (!webview || webview.__muonicBridgeAttached) return;
    webview.__muonicBridgeAttached = true;

    webview.addEventListener("DOMWindowCreated", function () {
      injectBridge(webview);
    }, true);
    webview.addEventListener("load", function () {
      injectBridge(webview);
    }, true);

    try {
      if (webview.contentWindow && webview.contentWindow.document) {
        injectBridge(webview);
      }
    } catch (e) {
      /* todavía no hay documento de contenido */
    }
  }

  /* Primera pasada: antes de que el wrapper nativo termine de crear la
   * ventana (importante para hidechrome y el tamaño inicial). */
  try {
    applyWindowConfig();
    initIpc();
  } catch (e) {
    dump("[MuonicJS FATAL ERROR] " + e + "\n");
  }

  window.addEventListener("load", function () {
    try {
      applyWindowConfig();
      attachBridge();
      loadContent();
    } catch (e) {
      dump("[MuonicJS FATAL ERROR] " + e + "\n");
    }
  });
})();
