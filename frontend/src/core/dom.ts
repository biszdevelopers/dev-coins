export type Child = Node | string | null | undefined;

export interface SelectOption {
  value: string;
  label: string;
}

var idCounter = 0;

export function el(tag: string, className?: string): HTMLElement {
  var node = document.createElement(tag);
  if (className) {
    node.className = className;
  }
  return node;
}

export function textEl(tag: string, text: string, className?: string): HTMLElement {
  var node = el(tag, className);
  node.textContent = text;
  return node;
}

export function heading(text: string, level: number): HTMLElement {
  var safeLevel = level < 1 ? 1 : level > 4 ? 4 : Math.round(level);
  return textEl("h" + safeLevel, text);
}

export function paragraph(text: string, className?: string): HTMLElement {
  return textEl("p", text, className);
}

export function append(parent: Node, child: Child): void {
  if (child === null || typeof child === "undefined") {
    return;
  }
  if (typeof child === "string") {
    parent.appendChild(document.createTextNode(child));
    return;
  }
  parent.appendChild(child);
}

export function appendAll(parent: Node, children: Child[]): void {
  var index: number;
  for (index = 0; index < children.length; index += 1) {
    append(parent, children[index]);
  }
}

export function clearChildren(node: Node): void {
  while (node.firstChild) {
    node.removeChild(node.firstChild);
  }
}

export function setHidden(node: HTMLElement, hidden: boolean): void {
  if (hidden) {
    node.setAttribute("hidden", "hidden");
  } else {
    node.removeAttribute("hidden");
  }
}

export function inputEl(name: string, type: string, value?: string): HTMLInputElement {
  var input = document.createElement("input");
  input.type = type;
  input.name = name;
  if (typeof value !== "undefined") {
    input.value = value;
  }
  return input;
}

export function textAreaEl(name: string, rows: number, value?: string): HTMLTextAreaElement {
  var area = document.createElement("textarea");
  area.name = name;
  area.rows = rows;
  if (typeof value !== "undefined") {
    area.value = value;
  }
  return area;
}

export function selectEl(
  name: string,
  options: SelectOption[],
  multiple?: boolean,
): HTMLSelectElement {
  var select = document.createElement("select");
  select.name = name;
  if (multiple) {
    select.multiple = true;
  }
  var index: number;
  for (index = 0; index < options.length; index += 1) {
    var spec = options[index];
    if (!spec) {
      continue;
    }
    var option = document.createElement("option");
    option.value = spec.value;
    option.textContent = spec.label;
    select.appendChild(option);
  }
  return select;
}

export function buttonEl(
  label: string,
  type: "button" | "submit" | "reset",
  className?: string,
): HTMLButtonElement {
  var button = document.createElement("button");
  button.type = type;
  button.textContent = label;
  if (className) {
    button.className = className;
  }
  return button;
}

export function linkEl(href: string, label: string): HTMLAnchorElement {
  var link = document.createElement("a");
  link.href = href;
  link.textContent = label;
  return link;
}

function ensureControlId(control: HTMLElement): string {
  if (control.id) {
    return control.id;
  }
  idCounter += 1;
  control.id = "field-" + idCounter;
  return control.id;
}

export function formField(labelText: string, control: HTMLElement, hint?: string): HTMLElement {
  var row = el("div", "form-row");
  var id = ensureControlId(control);
  var label = document.createElement("label");
  label.setAttribute("for", id);
  label.textContent = labelText;
  row.appendChild(label);
  row.appendChild(control);
  if (hint) {
    idCounter += 1;
    var hintId = "hint-" + idCounter;
    var hintNode = paragraph(hint, "hint");
    hintNode.id = hintId;
    var describedBy = control.getAttribute("aria-describedby");
    control.setAttribute("aria-describedby", describedBy ? describedBy + " " + hintId : hintId);
    row.appendChild(hintNode);
  }
  return row;
}

export function checkboxField(labelText: string, name: string, checked: boolean): HTMLElement {
  var row = document.createElement("label");
  row.className = "checkbox-row";
  var input = document.createElement("input");
  input.type = "checkbox";
  input.name = name;
  input.checked = checked;
  row.appendChild(input);
  row.appendChild(document.createTextNode(labelText));
  return row;
}

export function alertBox(): HTMLElement {
  var box = el("div", "alert alert-error");
  box.setAttribute("role", "alert");
  setHidden(box, true);
  return box;
}

export function setNotice(box: HTMLElement, message: string, kind: string): void {
  if (!message) {
    box.textContent = "";
    setHidden(box, true);
    return;
  }
  box.className = "alert alert-" + kind;
  box.setAttribute("role", kind === "error" ? "alert" : "status");
  box.textContent = message;
  setHidden(box, false);
}

export function tableEl(
  headers: string[],
  rows: Array<Array<Child>>,
  className?: string,
): HTMLTableElement {
  var table = document.createElement("table");
  if (className) {
    table.className = className;
  }
  var thead = document.createElement("thead");
  var headRow = document.createElement("tr");
  var index: number;
  for (index = 0; index < headers.length; index += 1) {
    var th = document.createElement("th");
    th.setAttribute("scope", "col");
    var header = headers[index];
    th.textContent = typeof header === "string" ? header : "";
    headRow.appendChild(th);
  }
  thead.appendChild(headRow);
  table.appendChild(thead);

  var tbody = document.createElement("tbody");
  if (rows.length === 0) {
    var emptyRow = document.createElement("tr");
    var emptyCell = document.createElement("td");
    emptyCell.colSpan = headers.length;
    emptyCell.className = "muted";
    emptyCell.textContent = "No records.";
    emptyRow.appendChild(emptyCell);
    tbody.appendChild(emptyRow);
  } else {
    for (index = 0; index < rows.length; index += 1) {
      var cells = rows[index];
      if (!cells) {
        continue;
      }
      var row = document.createElement("tr");
      var cellIndex: number;
      for (cellIndex = 0; cellIndex < cells.length; cellIndex += 1) {
        var cell = document.createElement("td");
        var cellHeader = headers[cellIndex];
        if (typeof cellHeader === "string" && cellHeader) {
          cell.setAttribute("data-label", cellHeader);
        }
        append(cell, cells[cellIndex]);
        row.appendChild(cell);
      }
      tbody.appendChild(row);
    }
  }
  table.appendChild(tbody);
  return table;
}

export function wrapTable(table: HTMLTableElement): HTMLElement {
  var wrapper = el("div", "table-wrap");
  wrapper.setAttribute("tabindex", "0");
  wrapper.setAttribute("role", "region");
  wrapper.setAttribute("aria-label", "Table, scroll sideways if needed");
  wrapper.appendChild(table);
  return wrapper;
}

export function showLoading(container: HTMLElement, message: string): void {
  clearChildren(container);
  container.appendChild(paragraph(message, "muted loading-message"));
}

export function showEmpty(container: HTMLElement, message: string): void {
  clearChildren(container);
  var box = el("div", "empty-state");
  box.appendChild(paragraph(message, "muted"));
  container.appendChild(box);
}

export function showError(
  container: HTMLElement,
  message: string,
  onRetry?: () => void,
  helpHref?: string,
): void {
  clearChildren(container);
  var box = el("div", "alert alert-error error-state");
  box.setAttribute("role", "alert");
  var text = el("span");
  text.textContent = message;
  box.appendChild(text);
  var actions = el("span", "error-actions");
  if (onRetry) {
    var retry = buttonEl("Retry", "button");
    retry.addEventListener("click", onRetry);
    actions.appendChild(retry);
  }
  if (helpHref) {
    var help = linkEl(helpHref, "Open help");
    help.setAttribute("target", "_blank");
    help.setAttribute("rel", "noopener");
    actions.appendChild(help);
  }
  if (actions.childNodes.length > 0) {
    box.appendChild(actions);
  }
  container.appendChild(box);
}
