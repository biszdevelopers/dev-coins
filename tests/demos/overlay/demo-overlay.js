(function () {
  "use strict";

  function ready(callback) {
    if (document.readyState === "loading") {
      document.addEventListener("DOMContentLoaded", callback);
    } else {
      callback();
    }
  }

  function create() {
    if (document.getElementById("dcms-demo-caption")) {
      return;
    }
    var cursor = document.createElement("div");
    cursor.id = "dcms-demo-cursor";
    cursor.style.left = "30px";
    cursor.style.top = "30px";
    document.body.appendChild(cursor);

    var caption = document.createElement("div");
    caption.id = "dcms-demo-caption";
    caption.setAttribute("role", "status");
    document.body.appendChild(caption);

    var step = document.createElement("div");
    step.id = "dcms-demo-step";
    document.body.appendChild(step);

    var card = document.createElement("div");
    card.id = "dcms-demo-card";
    var panel = document.createElement("div");
    panel.className = "demo-card-panel";
    card.appendChild(panel);
    document.body.appendChild(card);

    var focus = document.createElement("div");
    focus.id = "dcms-demo-focus";
    document.body.appendChild(focus);

    document.addEventListener(
      "mousemove",
      function (event) {
        cursor.style.left = event.clientX + "px";
        cursor.style.top = event.clientY + "px";
      },
      true,
    );

    document.addEventListener(
      "mousedown",
      function (event) {
        cursor.style.left = event.clientX + "px";
        cursor.style.top = event.clientY + "px";
        var ripple = document.createElement("div");
        ripple.className = "dcms-demo-ripple";
        ripple.style.left = event.clientX + "px";
        ripple.style.top = event.clientY + "px";
        document.body.appendChild(ripple);
        window.setTimeout(function () {
          if (ripple.parentNode) {
            ripple.parentNode.removeChild(ripple);
          }
        }, 500);
      },
      true,
    );
  }

  function card(kicker, title, lines, tone) {
    var node = document.getElementById("dcms-demo-card");
    if (!node) {
      return;
    }
    var panel = node.querySelector(".demo-card-panel");
    panel.innerHTML = "";
    if (kicker) {
      var kickerNode = document.createElement("div");
      kickerNode.className = "demo-card-kicker";
      kickerNode.textContent = kicker;
      panel.appendChild(kickerNode);
    }
    var heading = document.createElement("h1");
    heading.textContent = title;
    panel.appendChild(heading);
    var index;
    for (index = 0; index < lines.length; index += 1) {
      var line = document.createElement("p");
      line.textContent = lines[index];
      panel.appendChild(line);
    }
    if (tone === "end") {
      panel.style.borderColor = "#008000";
      if (heading) {
        heading.style.color = "#005500";
      }
    } else {
      panel.style.borderColor = "#1a3a6b";
      heading.style.color = "#1a3a6b";
    }
    node.className = "visible";
  }

  ready(function () {
    create();
    window.DCMSDemo = {
      caption: function (text) {
        var node = document.getElementById("dcms-demo-caption");
        if (!node) {
          return;
        }
        node.textContent = text || "";
        node.className = text ? "visible" : "";
      },
      step: function (label, text) {
        var node = document.getElementById("dcms-demo-step");
        if (node) {
          node.textContent = label || "";
          node.className = label ? "visible" : "";
        }
        window.DCMSDemo.caption(text || "");
      },
      hideStep: function () {
        var node = document.getElementById("dcms-demo-step");
        if (node) {
          node.className = "";
        }
        window.DCMSDemo.caption("");
      },
      title: function (title, subtitle, lines) {
        window.DCMSDemo.caption("");
        var node = document.getElementById("dcms-demo-step");
        if (node) {
          node.className = "";
        }
        card("DCMS demo", title, [subtitle].concat(lines || []), "title");
      },
      end: function (title, lines) {
        window.DCMSDemo.caption("");
        var node = document.getElementById("dcms-demo-step");
        if (node) {
          node.className = "";
        }
        card("Result", title, lines || [], "end");
      },
      hideCard: function () {
        var node = document.getElementById("dcms-demo-card");
        if (node) {
          node.className = "";
        }
      },
      focus: function (selector) {
        var target = null;
        try {
          target = typeof selector === "string" ? document.querySelector(selector) : selector;
        } catch (error) {
          target = null;
        }
        var box = document.getElementById("dcms-demo-focus");
        if (!box) {
          return;
        }
        if (!target) {
          box.style.display = "none";
          return;
        }
        if (target.scrollIntoView) {
          target.scrollIntoView({ block: "center", inline: "nearest" });
        }
        var rect = target.getBoundingClientRect();
        box.style.display = "block";
        box.style.left = rect.left - 4 + "px";
        box.style.top = rect.top - 4 + "px";
        box.style.width = rect.width + 8 + "px";
        box.style.height = rect.height + 8 + "px";
      },
      clearFocus: function () {
        var box = document.getElementById("dcms-demo-focus");
        if (box) {
          box.style.display = "none";
        }
      },
      setCursorVisible: function (visible) {
        var node = document.getElementById("dcms-demo-cursor");
        if (node) {
          node.style.display = visible ? "block" : "none";
        }
      },
      clean: function () {
        var ids = ["dcms-demo-caption", "dcms-demo-step", "dcms-demo-card", "dcms-demo-focus", "dcms-demo-cursor"];
        var index;
        for (index = 0; index < ids.length; index += 1) {
          var node = document.getElementById(ids[index]);
          if (node) {
            node.style.display = "none";
          }
        }
      },
    };
  });
})();
