(function () {
  "use strict";

  var THEME_KEY = "dcms.theme.v1";
  var SIMPLE_KEY = "dcms.simple.v1";
  var root = document.documentElement;
  var media = window.matchMedia
    ? window.matchMedia("(prefers-color-scheme: dark)")
    : null;

  function read(key) {
    try {
      return window.localStorage.getItem(key);
    } catch (error) {
      return null;
    }
  }

  function write(key, value) {
    try {
      if (value === null) {
        window.localStorage.removeItem(key);
      } else {
        window.localStorage.setItem(key, value);
      }
    } catch (error) {
      // Storage can be unavailable in private browsing; the toggle still works.
    }
  }

  function systemTheme() {
    return media && media.matches ? "dark" : "light";
  }

  function resolvedTheme() {
    var saved = read(THEME_KEY);
    return saved === "light" || saved === "dark" ? saved : systemTheme();
  }

  function simpleEnabled() {
    return read(SIMPLE_KEY) === "on";
  }

  function dispatch(name, detail) {
    var event;
    try {
      event = new CustomEvent(name, { detail: detail });
    } catch (error) {
      event = document.createEvent("CustomEvent");
      event.initCustomEvent(name, false, false, detail);
    }
    document.dispatchEvent(event);
  }

  function updateThemeMetadata(theme) {
    var metas = document.querySelectorAll('meta[name="theme-color"]');
    var index;
    for (index = 0; index < metas.length; index += 1) {
      metas[index].setAttribute("content", theme === "dark" ? "#152238" : "#d4d0c8");
    }
  }

  function updateControls() {
    var theme = resolvedTheme();
    var simple = simpleEnabled();
    var themeButtons = document.querySelectorAll("[data-theme-toggle]");
    var simpleButtons = document.querySelectorAll("[data-simple-toggle]");
    var index;
    for (index = 0; index < themeButtons.length; index += 1) {
      var themeButton = themeButtons[index];
      themeButton.setAttribute("aria-pressed", theme === "dark" ? "true" : "false");
      var themeLabel = themeButton.getAttribute("data-theme-toggle-label");
      if (!themeLabel) {
        themeLabel = theme === "dark" ? "Light mode" : "Dark mode";
      } else {
        themeLabel = theme === "dark" ? "Switch to light mode" : "Switch to dark mode";
      }
      themeButton.textContent = themeLabel;
      themeButton.setAttribute("aria-label", themeLabel);
      themeButton.title = themeLabel;
    }
    for (index = 0; index < simpleButtons.length; index += 1) {
      var simpleButton = simpleButtons[index];
      simpleButton.setAttribute("aria-pressed", simple ? "true" : "false");
      var label = simple ? "Simple mode: on" : "Simple mode: off";
      simpleButton.textContent = label;
      simpleButton.setAttribute("aria-label", label);
      simpleButton.title = "Simple mode uses larger text, fewer visible groups and step guidance. All features stay available.";
    }
  }

  function applyTheme(theme, persist) {
    var next = theme === "dark" ? "dark" : "light";
    root.setAttribute("data-theme", next);
    if (persist) {
      write(THEME_KEY, next);
    }
    updateThemeMetadata(next);
    updateControls();
    dispatch("dcms:themechange", { theme: next });
  }

  var initialTheme = read(THEME_KEY);
  applyTheme(initialTheme === "light" || initialTheme === "dark" ? initialTheme : systemTheme(), false);

  function applySimple(value, persist) {
    var enabled = value === true || value === "on";
    root.setAttribute("data-simple", enabled ? "on" : "off");
    if (persist) {
      write(SIMPLE_KEY, enabled ? "on" : "off");
    }
    updateControls();
    dispatch("dcms:simplechange", { simple: enabled });
  }

  applySimple(simpleEnabled(), false);

  function toggleTheme() {
    applyTheme(resolvedTheme() === "dark" ? "light" : "dark", true);
    return false;
  }

  function toggleSimple() {
    applySimple(!simpleEnabled(), true);
    return false;
  }

  document.addEventListener("click", function (event) {
    var target = event.target;
    if (!target || !target.closest) {
      return;
    }
    var themeButton = target.closest("[data-theme-toggle]");
    if (themeButton) {
      event.preventDefault();
      toggleTheme();
      return;
    }
    var simpleButton = target.closest("[data-simple-toggle]");
    if (simpleButton) {
      event.preventDefault();
      toggleSimple();
    }
  });

  if (media) {
    var onSystemChange = function () {
      var saved = read(THEME_KEY);
      if (saved !== "light" && saved !== "dark") {
        applyTheme(systemTheme(), false);
      }
    };
    if (media.addEventListener) {
      media.addEventListener("change", onSystemChange);
    } else if (media.addListener) {
      media.addListener(onSystemChange);
    }
  }

  document.addEventListener("DOMContentLoaded", updateControls);

  window.DCMSTheme = {
    resolvedTheme: resolvedTheme,
    setTheme: function (theme) {
      applyTheme(theme, true);
    },
    toggleTheme: toggleTheme,
    simpleEnabled: simpleEnabled,
    setSimple: function (enabled) {
      applySimple(!!enabled, true);
    },
    toggleSimple: toggleSimple
  };
})();
