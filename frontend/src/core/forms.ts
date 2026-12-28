import { el } from "./dom";

export function normalizeOneTimeCode(value: string): string {
  return value.replace(/[\s-]+/g, "").toLowerCase();
}

export function addPasswordVisibilityToggles(root: ParentNode): void {
  var inputs = root.querySelectorAll('input[type="password"]');
  var index: number;
  for (index = 0; index < inputs.length; index += 1) {
    var input = inputs[index] as HTMLInputElement | null;
    if (!input || input.getAttribute("data-password-toggle-bound") === "1") {
      continue;
    }
    var parent = input.parentNode as HTMLElement | null;
    if (!parent) {
      continue;
    }
    input.setAttribute("data-password-toggle-bound", "1");
    var wrapper = el("span", "password-field");
    parent.insertBefore(wrapper, input);
    wrapper.appendChild(input);
    var toggle = el("button", "password-toggle") as HTMLButtonElement;
    toggle.type = "button";
    toggle.textContent = "Show";
    toggle.setAttribute("aria-label", "Show characters");
    toggle.title = "Show password";
    toggle.setAttribute("aria-pressed", "false");
    toggle.setAttribute("data-action", "toggle-password-visibility");
    toggle.addEventListener("click", function (event) {
      event.preventDefault();
      var passwordInput = wrapper.querySelector('input') as HTMLInputElement | null;
      if (!passwordInput) {
        return;
      }
      var show = passwordInput.type === "password";
      passwordInput.type = show ? "text" : "password";
      toggle.textContent = show ? "Hide" : "Show";
      toggle.setAttribute("aria-label", show ? "Hide characters" : "Show characters");
      toggle.title = show ? "Hide password" : "Show password";
      toggle.setAttribute("aria-pressed", show ? "true" : "false");
    });
    wrapper.appendChild(toggle);
  }
}

export function observePasswordToggles(root: HTMLElement): void {
  addPasswordVisibilityToggles(root);
  if (typeof MutationObserver === "undefined") {
    return;
  }
  var observer = new MutationObserver(function () {
    addPasswordVisibilityToggles(root);
  });
  observer.observe(root, { childList: true, subtree: true });
}

export function safeNextPath(search: string): string {
  var query = search.charAt(0) === "?" ? search.substring(1) : search;
  var parts = query.split("&");
  var index: number;
  for (index = 0; index < parts.length; index += 1) {
    var pair = parts[index];
    if (!pair) {
      continue;
    }
    var equals = pair.indexOf("=");
    var key = equals >= 0 ? pair.substring(0, equals) : pair;
    if (decodeURIComponent(key) !== "next") {
      continue;
    }
    var raw = equals >= 0 ? pair.substring(equals + 1) : "";
    var value = "";
    try {
      value = decodeURIComponent(raw);
    } catch (error) {
      void error;
      return "";
    }
    if (
      value.charAt(0) !== "/" ||
      value.charAt(1) === "/" ||
      value.indexOf("\\") >= 0 ||
      value.indexOf("/login.html") === 0
    ) {
      return "";
    }
    return value;
  }
  return "";
}
