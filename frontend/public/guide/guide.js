(function () {
  "use strict";

  var root = document.documentElement;
  root.className += (root.className ? " " : "") + "guide-js";

  function currentTheme() {
    return root.getAttribute("data-theme") === "dark" ? "dark" : "light";
  }

  function applyThemeImages() {
    var images = document.querySelectorAll("img[data-light][data-dark]");
    var dark = currentTheme() === "dark";
    var index;
    for (index = 0; index < images.length; index += 1) {
      var image = images[index];
      var next = dark ? image.getAttribute("data-dark") : image.getAttribute("data-light");
      if (next && image.getAttribute("src") !== next) {
        image.setAttribute("src", next);
      }
    }
  }

  document.addEventListener("dcms:themechange", applyThemeImages);
  applyThemeImages();
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", applyThemeImages);
  }

  function bindNavigation() {
    var toggle = document.querySelector("[data-guide-nav-toggle]");
    var sidebar = document.querySelector("[data-guide-sidebar]");
    if (!toggle || !sidebar) {
      return;
    }
    function setOpen(open) {
      if (open) {
        sidebar.className += sidebar.className.indexOf("open") < 0 ? " open" : "";
      } else {
        sidebar.className = sidebar.className.replace(/\bopen\b/g, "").replace(/\s+/g, " ").replace(/^\s+|\s+$/g, "");
      }
      toggle.setAttribute("aria-expanded", open ? "true" : "false");
      toggle.textContent = open ? "Hide contents" : "Contents";
    }
    toggle.addEventListener("click", function () {
      setOpen(sidebar.className.indexOf("open") < 0);
    });
    document.addEventListener("keydown", function (event) {
      if ((event.key === "Escape" || event.keyCode === 27) && sidebar.className.indexOf("open") >= 0) {
        setOpen(false);
        toggle.focus();
      }
    });
  }

  function bindSearch() {
    var form = document.querySelector("[data-guide-search]");
    var input = document.getElementById("guide-search-input");
    var results = document.querySelector("[data-guide-results]");
    if (!form || !input || !results) {
      return;
    }
    var entries = null;
    var loading = false;
    var pendingQuery = null;

    function clearElement(node) {
      while (node.firstChild) {
        node.removeChild(node.firstChild);
      }
    }

    function hideResults() {
      results.setAttribute("hidden", "hidden");
    }

    function showResults() {
      results.removeAttribute("hidden");
    }

    function loadIndex() {
      if (entries !== null || loading) {
        return;
      }
      loading = true;
      var xhr = new XMLHttpRequest();
      xhr.open("GET", "search-index.json", true);
      xhr.setRequestHeader("Accept", "application/json");
      xhr.onload = function () {
        loading = false;
        if (xhr.status < 200 || xhr.status >= 300 || !xhr.responseText) {
          entries = [];
          if (pendingQuery !== null) {
            runSearch(pendingQuery);
            pendingQuery = null;
          }
          return;
        }
        try {
          var parsed = JSON.parse(xhr.responseText);
          var raw = parsed && Array.isArray(parsed.entries) ? parsed.entries : [];
          var list = [];
          var index;
          for (index = 0; index < raw.length; index += 1) {
            var item = raw[index];
            if (!item || typeof item.title !== "string" || typeof item.url !== "string") {
              continue;
            }
            list.push({
              title: item.title,
              url: item.url,
              summary: typeof item.summary === "string" ? item.summary : "",
              section: typeof item.section === "string" ? item.section : "",
              headings: Array.isArray(item.headings) ? item.headings.join(" ") : ""
            });
          }
          entries = list;
        } catch (error) {
          entries = [];
        }
        if (pendingQuery !== null) {
          runSearch(pendingQuery);
          pendingQuery = null;
        }
      };
      xhr.onerror = function () {
        loading = false;
        entries = [];
        if (pendingQuery !== null) {
          runSearch(pendingQuery);
          pendingQuery = null;
        }
      };
      xhr.send(null);
    }

    function scoreEntry(entry, terms) {
      var title = entry.title.toLowerCase();
      var summary = entry.summary.toLowerCase();
      var section = entry.section.toLowerCase();
      var headings = entry.headings.toLowerCase();
      var score = 0;
      var index;
      for (index = 0; index < terms.length; index += 1) {
        var term = terms[index];
        var found = false;
        if (title.indexOf(term) >= 0) {
          score += title.indexOf(term) === 0 ? 8 : 5;
          found = true;
        }
        if (summary.indexOf(term) >= 0) {
          score += 2;
          found = true;
        }
        if (section.indexOf(term) >= 0) {
          score += 3;
          found = true;
        }
        if (headings.indexOf(term) >= 0) {
          score += 3;
          found = true;
        }
        if (!found) {
          return 0;
        }
      }
      return score;
    }

    function renderResults(query, matches) {
      clearElement(results);
      var head = document.createElement("div");
      head.className = "guide-search-head";
      var status = document.createElement("strong");
      status.textContent =
        matches.length === 0
          ? "No guide page matches \"" + query + "\""
          : matches.length + (matches.length === 1 ? " result" : " results") + " for \"" + query + "\"";
      head.appendChild(status);
      var clear = document.createElement("button");
      clear.type = "button";
      clear.className = "guide-button";
      clear.textContent = "Clear search";
      clear.addEventListener("click", function () {
        input.value = "";
        hideResults();
        input.focus();
      });
      head.appendChild(clear);
      results.appendChild(head);

      if (matches.length === 0) {
        var hint = document.createElement("p");
        hint.className = "guide-search-summary";
        hint.textContent = "Try a simpler word such as wallet, bounty, password, glossary, or treasury.";
        results.appendChild(hint);
        showResults();
        return;
      }

      var list = document.createElement("ul");
      list.className = "guide-search-list";
      var index;
      for (index = 0; index < matches.length; index += 1) {
        var entry = matches[index];
        var item = document.createElement("li");
        var link = document.createElement("a");
        var url = entry.url;
        if (/^javascript:/i.test(url)) {
          url = "#";
        }
        link.setAttribute("href", url);
        link.textContent = entry.title;
        item.appendChild(link);
        if (entry.section) {
          var meta = document.createElement("span");
          meta.className = "guide-search-meta";
          meta.textContent = entry.section;
          item.appendChild(meta);
        }
        if (entry.summary) {
          var summary = document.createElement("p");
          summary.className = "guide-search-summary";
          summary.textContent = entry.summary;
          item.appendChild(summary);
        }
        list.appendChild(item);
      }
      results.appendChild(list);
      showResults();
    }

    function runSearch(rawQuery) {
      var query = rawQuery.replace(/^\s+|\s+$/g, "");
      if (!query) {
        hideResults();
        return;
      }
      if (entries === null) {
        pendingQuery = query;
        loadIndex();
        return;
      }
      var terms = query.toLowerCase().split(/\s+/);
      var matches = [];
      var index;
      for (index = 0; index < entries.length; index += 1) {
        var score = scoreEntry(entries[index], terms);
        if (score > 0) {
          matches.push({ entry: entries[index], score: score, order: index });
        }
      }
      matches.sort(function (a, b) {
        if (b.score !== a.score) {
          return b.score - a.score;
        }
        return a.order - b.order;
      });
      var top = [];
      var limit = matches.length > 30 ? 30 : matches.length;
      for (index = 0; index < limit; index += 1) {
        top.push(matches[index].entry);
      }
      renderResults(query, top);
    }

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      runSearch(input.value);
    });
    input.addEventListener("input", function () {
      if (entries === null && input.value.replace(/^\s+|\s+$/g, "")) {
        pendingQuery = input.value;
        loadIndex();
        return;
      }
      runSearch(input.value);
    });
    input.addEventListener("keydown", function (event) {
      if (event.key === "Escape" || event.keyCode === 27) {
        hideResults();
      }
    });

    var initial = "";
    try {
      initial = new URLSearchParams(window.location.search).get("q") || "";
    } catch (error) {
      initial = "";
    }
    if (initial) {
      input.value = initial;
      pendingQuery = initial;
      loadIndex();
    }
  }

  bindNavigation();
  bindSearch();
})();
