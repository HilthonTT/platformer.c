// The browser side of src/frontend/web.c, linked into the web build with
// --js-library.

addToLibrary({
  $platformerUnsaved: false,

  web_init__deps: ["$FS", "$IDBFS", "$stringToNewUTF8", "$platformerUnsaved"],
  web_init: () => {
    // The data folder lives in IndexedDB, so progress, settings, ghosts and
    // the player's own levels survive a reload. Loading it is asynchronous;
    // the game starts once it is done, or without it if it fails.
    try {
      FS.mkdirTree("/platformer");
      FS.mount(IDBFS, {}, "/platformer");
      FS.syncfs(true, (err) => {
        if (err) {
          console.warn("platformer: could not load browser storage", err);
        }
        _web_storage_ready();
      });
    } catch (err) {
      console.warn("platformer: browser storage is unavailable", err);
      _web_storage_ready();
    }

    // Ctrl+V reaches the page as a paste event, the only way a page can
    // read the clipboard without asking for permission.
    document.addEventListener("paste", (event) => {
      const text = event.clipboardData
        ? event.clipboardData.getData("text")
        : "";
      if (text) {
        event.preventDefault();
        _web_deliver_paste(stringToNewUTF8(text));
      }
    });

    // Unsaved work in the editor: the browser asks before leaving.
    window.addEventListener("beforeunload", (event) => {
      if (platformerUnsaved) {
        event.preventDefault();
        event.returnValue = "";
      }
    });
  },

  web_persist__deps: ["$FS"],
  web_persist: () => {
    FS.syncfs(false, (err) => {
      if (err) {
        console.warn("platformer: could not save to browser storage", err);
      }
    });
  },

  web_is_fullscreen: () => (document.fullscreenElement ? 1 : 0),

  // The whole page goes fullscreen, and the game fits its canvas to the
  // window as it does to any other size. Browsers allow this only just
  // after a key press or click, which is when the game asks.
  web_set_fullscreen: (on) => {
    if (on && !document.fullscreenElement) {
      const page = document.documentElement;
      if (page.requestFullscreen) {
        page.requestFullscreen().catch(() => {});
      }
    } else if (!on && document.fullscreenElement) {
      document.exitFullscreen().catch(() => {});
    }
  },

  web_set_unsaved__deps: ["$platformerUnsaved"],
  web_set_unsaved: (unsaved) => {
    platformerUnsaved = !!unsaved;
  },
});
