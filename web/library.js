// The browser side of src/frontend/web.c, linked into the web build with
// --js-library.

addToLibrary({
  $platformerUnsaved: false,
  $platformerCursorOnPage: false,
  // Set when the saved files could not be loaded. Writing the data folder
  // back would then delete them from the browser's storage, so nothing is
  // written for the rest of the session.
  $platformerNoSave: false,
  // Set when the browser refused to go fullscreen, until the game asks.
  $platformerFullscreenRefused: false,
  // The fingers on the screen, in canvas pixels, for the touch controls.
  $platformerTouches: [],

  web_init__deps: [
    "$FS",
    "$IDBFS",
    "$stringToNewUTF8",
    "$platformerUnsaved",
    "$platformerCursorOnPage",
    "$platformerNoSave",
    "$platformerTouches",
  ],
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
          platformerNoSave = true;
        }
        _web_storage_ready();
      });
    } catch (err) {
      console.warn("platformer: browser storage is unavailable", err);
      platformerNoSave = true;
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

    // Browsers start audio paused until the player interacts with the page,
    // and miniaudio only resumes it on a click or touch. Key presses count
    // too, so the game has sound when played with only the keyboard.
    const resumeAudio = () => {
      const audio = window.miniaudio;
      if (
        audio &&
        audio.devices.some(
          (device) =>
            device && device.webaudio && device.webaudio.state !== "running",
        )
      ) {
        audio.unlock();
      }
    };
    for (const type of ["keydown", "pointerdown", "touchend"]) {
      document.addEventListener(type, resumeAudio, true);
    }

    // Whether the mouse is over the page, for the game's own cursor. A
    // finger moves the pointer too, but has no cursor.
    document.addEventListener("pointermove", (event) => {
      platformerCursorOnPage = event.pointerType === "mouse";
    });

    // Every finger on the screen, for the touch controls. raylib keeps
    // track of touches by their place in the list rather than by finger,
    // which mixes them up when one of several is lifted.
    const trackTouches = (event) => {
      const canvas = Module.canvas;
      const rect = canvas.getBoundingClientRect();
      const sx = rect.width > 0 ? canvas.width / rect.width : 1;
      const sy = rect.height > 0 ? canvas.height / rect.height : 1;
      platformerTouches.length = 0;
      for (const touch of event.touches) {
        platformerTouches.push({
          x: (touch.clientX - rect.left) * sx,
          y: (touch.clientY - rect.top) * sy,
        });
      }
      platformerCursorOnPage = false;
    };
    for (const type of ["touchstart", "touchmove", "touchend", "touchcancel"]) {
      window.addEventListener(type, trackTouches, {
        capture: true,
        passive: true,
      });
    }
    document.documentElement.addEventListener("pointerleave", () => {
      platformerCursorOnPage = false;
    });

    // Unsaved work in the editor: the browser asks before leaving.
    window.addEventListener("beforeunload", (event) => {
      if (platformerUnsaved) {
        event.preventDefault();
        event.returnValue = "";
      }
    });
  },

  web_persist__deps: ["$FS", "$platformerNoSave"],
  web_persist: () => {
    if (platformerNoSave) {
      return;
    }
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
  web_set_fullscreen__deps: ["$platformerFullscreenRefused"],
  web_set_fullscreen: (on) => {
    if (on && !document.fullscreenElement) {
      const page = document.documentElement;
      if (page.requestFullscreen) {
        page.requestFullscreen().catch(() => {
          platformerFullscreenRefused = true;
        });
      } else {
        platformerFullscreenRefused = true;
      }
    } else if (!on && document.fullscreenElement) {
      document.exitFullscreen().catch(() => {});
    }
  },

  web_fullscreen_refused__deps: ["$platformerFullscreenRefused"],
  web_fullscreen_refused: () => {
    const refused = platformerFullscreenRefused;
    platformerFullscreenRefused = false;
    return refused ? 1 : 0;
  },

  // The page reads this to let / and ' through while a title is typed.
  web_set_typing: (typing) => {
    window.platformerTyping = !!typing;
  },

  web_cursor_on_page__deps: ["$platformerCursorOnPage"],
  web_cursor_on_page: () => (platformerCursorOnPage ? 1 : 0),

  web_touch_count__deps: ["$platformerTouches"],
  web_touch_count: () => platformerTouches.length,

  web_touch_x__deps: ["$platformerTouches"],
  web_touch_x: (i) => (platformerTouches[i] ? platformerTouches[i].x : 0),

  web_touch_y__deps: ["$platformerTouches"],
  web_touch_y: (i) => (platformerTouches[i] ? platformerTouches[i].y : 0),

  web_set_unsaved__deps: ["$platformerUnsaved"],
  web_set_unsaved: (unsaved) => {
    platformerUnsaved = !!unsaved;
  },
});
