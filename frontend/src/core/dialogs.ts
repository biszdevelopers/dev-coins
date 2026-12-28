import { buttonEl, el, formField, inputEl, paragraph, setHidden, setNotice, textAreaEl } from "./dom";

export interface DialogField {
  name: string;
  label: string;
  type?: "text" | "textarea" | "password";
  value?: string;
  hint?: string;
  required?: boolean;
  minLength?: number;
  maxLength?: number;
  inputMode?: string;
  autocomplete?: string;
  placeholder?: string;
}

export interface DialogOptions {
  title: string;
  message?: string;
  details?: string[];
  confirmLabel?: string;
  cancelLabel?: string;
  tone?: "primary" | "danger";
  fields?: DialogField[];
}

export interface DialogResult {
  values: { [name: string]: string };
}

var activeDialog: HTMLElement | null = null;
var activeReturnFocus: HTMLElement | null = null;

function focusableElements(container: HTMLElement): HTMLElement[] {
  var nodes = container.querySelectorAll(
    'a[href], button:not([disabled]), input:not([disabled]), select:not([disabled]), textarea:not([disabled]), [tabindex]:not([tabindex="-1"])',
  );
  var result: HTMLElement[] = [];
  var index: number;
  for (index = 0; index < nodes.length; index += 1) {
    var node = nodes[index] as HTMLElement | null;
    if (node) {
      result.push(node);
    }
  }
  return result;
}

export function openDialog(
  options: DialogOptions,
  callback: (result: DialogResult | null) => void,
): void {
  if (activeDialog) {
    var previous = activeDialog;
    activeDialog = null;
    if (previous.parentNode) {
      previous.parentNode.removeChild(previous);
    }
  }

  activeReturnFocus =
    document.activeElement && document.activeElement.tagName
      ? (document.activeElement as HTMLElement)
      : null;

  var backdrop = el("div", "dialog-backdrop");
  var dialog = el("div", "dialog panel");
  dialog.setAttribute("role", "dialog");
  dialog.setAttribute("aria-modal", "true");
  dialog.setAttribute("aria-labelledby", "dialog-title");
  dialog.setAttribute("data-action", "dialog");

  var title = el("h2");
  title.id = "dialog-title";
  title.textContent = options.title;
  dialog.appendChild(title);

  if (options.message) {
    dialog.appendChild(paragraph(options.message));
  }

  if (options.details && options.details.length > 0) {
    var list = el("ul", "dialog-details");
    var detailIndex: number;
    for (detailIndex = 0; detailIndex < options.details.length; detailIndex += 1) {
      var detail = options.details[detailIndex];
      if (detail) {
        var item = el("li");
        item.textContent = detail;
        list.appendChild(item);
      }
    }
    dialog.appendChild(list);
  }

  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  var feedback = el("div", "alert alert-error");
  feedback.setAttribute("role", "alert");
  setHidden(feedback, true);
  form.appendChild(feedback);

  var fields = options.fields ? options.fields : [];
  var controls: { [name: string]: HTMLInputElement | HTMLTextAreaElement } = {};
  var fieldIndex: number;
  for (fieldIndex = 0; fieldIndex < fields.length; fieldIndex += 1) {
    var field = fields[fieldIndex];
    if (!field) {
      continue;
    }
    var control: HTMLInputElement | HTMLTextAreaElement;
    if (field.type === "textarea") {
      control = textAreaEl(field.name, 4, field.value ? field.value : "");
    } else {
      control = inputEl(
        field.name,
        field.type === "password" ? "password" : "text",
        field.value ? field.value : "",
      );
      if (field.inputMode) {
        control.setAttribute("inputmode", field.inputMode);
      }
      if (field.autocomplete) {
        control.setAttribute("autocomplete", field.autocomplete);
      }
      if (field.placeholder) {
        control.setAttribute("placeholder", field.placeholder);
      }
    }
    if (field.maxLength) {
      control.setAttribute("maxlength", String(field.maxLength));
    }
    controls[field.name] = control;
    form.appendChild(formField(field.label, control, field.hint));
  }

  var actions = el("div", "dialog-actions");
  var cancelButton = buttonEl(
    options.cancelLabel ? options.cancelLabel : "Cancel",
    "button",
  );
  cancelButton.setAttribute("data-action", "dialog-cancel");
  var confirmButton = buttonEl(
    options.confirmLabel ? options.confirmLabel : "Continue",
    "submit",
    options.tone === "danger" ? "button-danger" : "button-primary",
  );
  confirmButton.setAttribute("data-action", "dialog-confirm");
  actions.appendChild(cancelButton);
  actions.appendChild(confirmButton);
  form.appendChild(actions);
  dialog.appendChild(form);

  function close(result: DialogResult | null): void {
    document.removeEventListener("keydown", onKeyDown, true);
    if (backdrop.parentNode) {
      backdrop.parentNode.removeChild(backdrop);
    }
    activeDialog = null;
    if (activeReturnFocus && activeReturnFocus.focus) {
      activeReturnFocus.focus();
    }
    activeReturnFocus = null;
    callback(result);
  }

  function onKeyDown(event: KeyboardEvent): void {
    if (event.key === "Escape" || event.keyCode === 27) {
      event.preventDefault();
      close(null);
      return;
    }
    if (event.key !== "Tab" && event.keyCode !== 9) {
      return;
    }
    var focusable = focusableElements(dialog);
    if (focusable.length === 0) {
      return;
    }
    var first = focusable[0];
    var last = focusable[focusable.length - 1];
    if (!first || !last) {
      return;
    }
    if (event.shiftKey && document.activeElement === first) {
      event.preventDefault();
      last.focus();
    } else if (!event.shiftKey && document.activeElement === last) {
      event.preventDefault();
      first.focus();
    }
  }

  cancelButton.addEventListener("click", function () {
    close(null);
  });

  backdrop.addEventListener("click", function (event) {
    if (event.target === backdrop) {
      close(null);
    }
  });

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    var values: { [name: string]: string } = {};
    var invalidControl: HTMLElement | null = null;
    var message = "";
    var index: number;
    for (index = 0; index < fields.length; index += 1) {
      var definition = fields[index];
      if (!definition) {
        continue;
      }
      var input = controls[definition.name];
      if (!input) {
        continue;
      }
      var value = input.value;
      var trimmed = value.replace(/^\s+|\s+$/g, "");
      if (definition.required && !trimmed) {
        invalidControl = input;
        message = "Enter " + definition.label.toLowerCase() + ".";
        break;
      }
      if (definition.minLength && trimmed.length < definition.minLength) {
        invalidControl = input;
        message =
          definition.label +
          " must be at least " +
          definition.minLength +
          " characters.";
        break;
      }
      values[definition.name] = value;
    }
    if (invalidControl) {
      setNotice(feedback, message, "error");
      invalidControl.focus();
      return;
    }
    close({ values: values });
  });

  document.addEventListener("keydown", onKeyDown, true);
  backdrop.appendChild(dialog);
  document.body.appendChild(backdrop);
  activeDialog = backdrop;
  var focusable = focusableElements(dialog);
  if (focusable.length > 0) {
    var initial = focusable[0];
    if (initial) {
      initial.focus();
    }
  }
}

export function confirmAction(options: DialogOptions, onConfirm: () => void): void {
  openDialog(options, function (result) {
    if (result) {
      onConfirm();
    }
  });
}

export function promptForText(
  options: DialogOptions,
  onSubmit: (value: string | null) => void,
): void {
  var fields: DialogField[] =
    options.fields && options.fields.length > 0
      ? options.fields
      : [{ name: "value", label: "Response", type: "textarea", required: true }];
  var request: DialogOptions = { title: options.title, fields: fields };
  if (options.message !== undefined) {
    request.message = options.message;
  }
  if (options.details !== undefined) {
    request.details = options.details;
  }
  if (options.confirmLabel !== undefined) {
    request.confirmLabel = options.confirmLabel;
  }
  if (options.cancelLabel !== undefined) {
    request.cancelLabel = options.cancelLabel;
  }
  if (options.tone !== undefined) {
    request.tone = options.tone;
  }
  openDialog(request, function (result) {
    if (!result) {
      onSubmit(null);
      return;
    }
    var first = fields[0];
    if (!first) {
      onSubmit(null);
      return;
    }
    var value = result.values[first.name];
    onSubmit(typeof value === "string" ? value : null);
  });
}

export function closeActiveDialog(): void {
  if (!activeDialog) {
    return;
  }
  var cancel = activeDialog.querySelector('[data-action="dialog-cancel"]') as HTMLButtonElement | null;
  if (cancel) {
    cancel.click();
  }
}
