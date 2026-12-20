import { buttonEl, clearChildren } from "./dom";

export interface TabItem {
  id: string;
  label: string;
}

export function renderTabs(
  tabBar: HTMLElement,
  panel: HTMLElement,
  prefix: string,
  tabs: TabItem[],
  activeId: string,
  onSelect: (id: string) => void,
): void {
  var focusWasInside = tabBar.contains(document.activeElement);
  clearChildren(tabBar);
  var panelId = prefix + "-panel";
  panel.id = panelId;
  panel.setAttribute("role", "tabpanel");
  var activeButton: HTMLButtonElement | null = null;
  var index: number;
  for (index = 0; index < tabs.length; index += 1) {
    var item = tabs[index];
    if (!item) {
      continue;
    }
    var button = buttonEl(item.label, "button", "tab");
    var selected = item.id === activeId;
    button.id = prefix + "-tab-" + item.id;
    button.setAttribute("role", "tab");
    button.setAttribute("aria-selected", selected ? "true" : "false");
    button.setAttribute("aria-controls", panelId);
    button.tabIndex = selected ? 0 : -1;
    if (selected) {
      activeButton = button;
      panel.setAttribute("aria-labelledby", button.id);
    }
    attachTabEvents(button, item.id, index, tabs, onSelect);
    tabBar.appendChild(button);
  }
  if (focusWasInside && activeButton) {
    activeButton.focus();
  }
}

function attachTabEvents(
  button: HTMLButtonElement,
  id: string,
  index: number,
  tabs: TabItem[],
  onSelect: (id: string) => void,
): void {
  button.addEventListener("click", function () {
    button.focus();
    onSelect(id);
  });
  button.addEventListener("keydown", function (event: KeyboardEvent) {
    var key = event.key || "";
    var code = event.keyCode;
    var target = -1;
    if (key === "ArrowRight" || code === 39) {
      target = (index + 1) % tabs.length;
    } else if (key === "ArrowLeft" || code === 37) {
      target = (index - 1 + tabs.length) % tabs.length;
    } else if (key === "Home" || code === 36) {
      target = 0;
    } else if (key === "End" || code === 35) {
      target = tabs.length - 1;
    }
    if (target < 0) {
      return;
    }
    event.preventDefault();
    var next = tabs[target];
    if (next) {
      onSelect(next.id);
    }
  });
}
