var activeSection = "";
var observer: MutationObserver | null = null;

function slugify(value: string): string {
  var lower = value.toLowerCase();
  var out = "";
  var lastDash = false;
  var index: number;
  for (index = 0; index < lower.length; index += 1) {
    var character = lower.charAt(index);
    if (
      (character >= "a" && character <= "z") ||
      (character >= "0" && character <= "9")
    ) {
      out += character;
      lastDash = false;
    } else if (!lastDash && out.length > 0) {
      out += "-";
      lastDash = true;
    }
  }
  while (out.length > 0 && out.charAt(out.length - 1) === "-") {
    out = out.substring(0, out.length - 1);
  }
  return out || "action";
}

function controlText(element: HTMLElement): string {
  var label = element.getAttribute("aria-label");
  if (label) {
    return label;
  }
  var text = element.textContent ? element.textContent : "";
  text = text.replace(/\s+/g, " ").replace(/^\s+|\s+$/g, "");
  if (text) {
    return text;
  }
  var name = element.getAttribute("name") || element.getAttribute("id");
  if (name) {
    return name;
  }
  if (element.tagName.toUpperCase() === "FORM") {
    return "form";
  }
  return element.tagName.toLowerCase();
}

function uniqueAction(root: ParentNode, base: string, element: HTMLElement): string {
  var candidate = base;
  var suffix = 2;
  while (true) {
    var existing = root.querySelector('[data-action="' + candidate + '"]');
    if (!existing || existing === element) {
      return candidate;
    }
    candidate = base + "-" + suffix;
    suffix += 1;
  }
}

export function tagControls(root: ParentNode, sectionId: string): void {
  var controls = root.querySelectorAll("button, summary, form, a[href^='#']");
  var index: number;
  for (index = 0; index < controls.length; index += 1) {
    var control = controls[index] as HTMLElement | null;
    if (!control || control.hasAttribute("data-action")) {
      continue;
    }
    var text = controlText(control);
    if (!text) {
      continue;
    }
    var base = sectionId + ":" + slugify(text);
    control.setAttribute("data-action", uniqueAction(root, base, control));
    control.setAttribute("data-action-label", text);
  }
}

export function setActionSection(sectionId: string, root: ParentNode): void {
  activeSection = sectionId;
  tagControls(root, activeSection);
}

export function observeActions(root: HTMLElement, getSection: () => string): void {
  if (observer) {
    observer.disconnect();
  }
  if (typeof MutationObserver === "undefined") {
    return;
  }
  observer = new MutationObserver(function (mutations) {
    var index: number;
    for (index = 0; index < mutations.length; index += 1) {
      var mutation = mutations[index];
      if (mutation && mutation.addedNodes.length > 0) {
        var section = getSection();
        if (section) {
          activeSection = section;
          tagControls(root, activeSection);
        }
        break;
      }
    }
  });
  observer.observe(root, { childList: true, subtree: true });
}
