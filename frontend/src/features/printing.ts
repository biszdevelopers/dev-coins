import { generateIdempotencyKey, get, post } from "../core/api-client";
import { getSession, hasAnyRole } from "../core/application";
import { confirmAction, promptForText } from "../core/dialogs";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  linkEl,
  paragraph,
  selectEl,
  setNotice,
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, humanize } from "../core/format";
import { isRecord, readItems, readNumber, readString } from "../core/json";
import { renderTabs } from "../core/tabs";
import type { TabItem } from "../core/tabs";
import { parseDc, requireText } from "../core/validation";

export function renderPrinting(container: HTMLElement): void {
  container.appendChild(heading("Printing", 1));
  container.appendChild(
    paragraph(
      "Order physical copies of Archive cards. Each print edition has a set price and quantity limit: you pay in DC, treasury approves the order, it is produced in a batch, and it is delivered to your address. Your digital cards stay in your Archive.",
      "muted",
    ),
  );

  var admin = hasAnyRole(["ADMIN", "MARKET_ADMIN"]);
  var feedback = alertBox();
  var tabBar = el("div", "tab-bar");
  tabBar.setAttribute("role", "tablist");
  var body = el("div");
  container.appendChild(feedback);
  container.appendChild(tabBar);
  container.appendChild(body);

  var editions: unknown[] = [];
  var orders: unknown[] = [];
  var cards: unknown[] = [];

  function setTab(name: string): void {
    var names: Array<[string, string]> = [
      ["editions", "Editions"],
      ["orders", "My print orders"],
    ];
    if (admin) {
      names.push(["manage", "Manage"]);
    }
    var tabs: TabItem[] = [];
    names.forEach(function (pair) {
      tabs.push({ id: pair[0], label: pair[1] });
    });
    renderTabs(tabBar, body, "printing", tabs, name, setTab);
    if (name === "editions") {
      loadEditions();
    } else if (name === "orders") {
      loadOrders();
    } else {
      loadManagement();
    }
  }

  function loadEditions(successMessage?: string): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Available print editions", 2));
    panel.appendChild(
      paragraph(
        "Choose an edition and quantity, enter the delivery address, and submit. DC is charged when you order. You can cancel a submitted order for a refund before treasury approves it.",
        "muted small",
      ),
    );
    var notice = alertBox();
    var list = el("div");
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var editionSelect = selectEl("edition_id", [], false);
    var quantity = inputEl("quantity", "number", "1");
    quantity.setAttribute("min", "1");
    var address = textAreaEl("delivery_address", 3);
    var submit = buttonEl("Submit print order", "submit", "button-primary");
    form.appendChild(formField("Edition", editionSelect));
    form.appendChild(formField("Quantity", quantity));
    form.appendChild(formField("Delivery address", address, "Handled as private evidence."));
    form.appendChild(submit);
    panel.appendChild(notice);
    panel.appendChild(list);
    panel.appendChild(form);
    body.appendChild(panel);
    if (successMessage) {
      setNotice(notice, successMessage, "success");
    }

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      if (!editionSelect.value) {
        setNotice(notice, "No print edition is available.", "error");
        return;
      }
      var addressText = address.value.trim();
      var addressError = requireText(addressText, "a delivery address", 1000);
      if (addressError) {
        setNotice(notice, addressError, "error");
        address.focus();
        return;
      }
      var quantityValue = parseInt(quantity.value, 10);
      if (isNaN(quantityValue) || quantityValue < 1) {
        setNotice(notice, "Enter a positive quantity.", "error");
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/print/editions/" + encodeURIComponent(editionSelect.value) + "/orders",
        { quantity: quantityValue, delivery_address: addressText },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          form.reset();
          quantity.value = "1";
          loadEditions("Print order submitted and paid in DC.");
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    showLoading(list, "Loading editions...");
    get<unknown>("/print/editions", function (error, data) {
      if (error) {
        showError(
          list,
          "Could not load print editions.",
          function () {
            setNotice(notice, "", "error");
            loadEditions();
          },
          "/guide/printing.html",
        );
        setNotice(notice, error.message, "error");
        return;
      }
      editions = readItems(data);
      clearChildren(editionSelect);
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < editions.length; index += 1) {
        var edition = editions[index];
        if (!isRecord(edition)) {
          continue;
        }
        var option = document.createElement("option");
        option.value = readString(edition, "id");
        option.textContent = readString(edition, "name");
        editionSelect.appendChild(option);
        rows.push([
          readString(edition, "name"),
          readString(edition, "card_name"),
          formatDc(readNumber(edition, "price_minor")),
          String(readNumber(edition, "quantity_limit")),
          humanize(readString(edition, "status")),
        ]);
      }
      clearChildren(list);
      if (rows.length === 0) {
        list.appendChild(paragraph("No print editions are active.", "muted"));
      } else {
        list.appendChild(
          wrapTable(tableEl(["Edition", "Card", "Price", "Limit", "Status"], rows)),
        );
      }
    });
  }

  function loadOrders(successMessage?: string): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Print orders", 2));
    panel.appendChild(
      paragraph(
        "Track your print orders here. Cancel a submitted order for a refund, or report a defect after delivery.",
        "muted small",
      ),
    );
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);
    body.appendChild(panel);
    if (successMessage) {
      setNotice(notice, successMessage, "success");
    }
    showLoading(list, "Loading print orders...");
    get<unknown>("/print/orders?limit=100", function (error, data) {
      if (error) {
        showError(
          list,
          "Could not load print orders.",
          function () {
            setNotice(notice, "", "error");
            loadOrders();
          },
          "/guide/printing.html",
        );
        setNotice(notice, error.message, "error");
        return;
      }
      orders = readItems(data);
      clearChildren(list);
      if (orders.length === 0) {
        list.appendChild(paragraph("No print orders yet.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var session = getSession();
      var currentUsername = session && session.member ? session.member.username : "";
      var index: number;
      for (index = 0; index < orders.length; index += 1) {
        var order = orders[index];
        if (!isRecord(order)) {
          continue;
        }
        var orderId = readString(order, "id");
        var status = readString(order, "status");
        var orderOwner = readString(order, "username");
        var actions = el("div", "table-actions");
        if (status === "SUBMITTED") {
          var cancel = buttonEl("Cancel", "button");
          cancel.setAttribute("data-print-order", orderId);
          cancel.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-print-order");
            if (!id) {
              return;
            }
            var printOrderId = id;
            confirmAction(
              {
                title: "Cancel this print order?",
                message: "The order is cancelled and its DC is refunded to your wallet.",
                confirmLabel: "Cancel and refund",
                cancelLabel: "Keep order",
                tone: "danger",
              },
              function () {
                button.disabled = true;
                post<unknown>(
                  "/print/orders/" + encodeURIComponent(printOrderId) + "/cancel",
                  {},
                  function (cancelError) {
                    button.disabled = false;
                    if (cancelError) {
                      setNotice(notice, cancelError.message, "error");
                      return;
                    }
                    loadOrders("Print order cancelled and refunded.");
                  },
                );
              },
            );
          });
          actions.appendChild(cancel);
        }
        if (
          status === "DELIVERED" &&
          currentUsername &&
          orderOwner === currentUsername
        ) {
          var reprint = buttonEl("Report defect", "button", "button-danger");
          reprint.setAttribute("data-print-order", orderId);
          reprint.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-print-order");
            if (!id) {
              return;
            }
            var defectOrderId = id;
            promptForText(
              {
                title: "Report a print defect",
                message: "Describe what is wrong with the printed card. Treasury reviews defect reports and may authorize a reprint or refund.",
                confirmLabel: "Submit defect report",
                fields: [
                  {
                    name: "defect_note",
                    label: "What is wrong with the card",
                    type: "textarea",
                    required: true,
                    minLength: 3,
                    hint: "At least 3 characters.",
                  },
                ],
              },
              function (note) {
                if (!note || note.trim().length < 3) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/print/orders/" + encodeURIComponent(defectOrderId) + "/reprint",
                  { defect_note: note.trim() },
                  function (reprintError) {
                    button.disabled = false;
                    if (reprintError) {
                      setNotice(notice, reprintError.message, "error");
                      return;
                    }
                    loadOrders("Reprint requested.");
                  },
                );
              },
            );
          });
          actions.appendChild(reprint);
        }
        rows.push([
          readString(order, "edition_name"),
          readString(order, "card_name"),
          String(readNumber(order, "quantity")),
          formatDc(readNumber(order, "total_minor")),
          humanize(status),
          readString(order, "batch_code") || "\u2014",
          actions,
        ]);
      }
      list.appendChild(
        wrapTable(
          tableEl(
            ["Edition", "Card", "Quantity", "Total", "Status", "Batch", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  function loadManagement(): void {
    if (!admin) {
      setTab("editions");
      return;
    }
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Manage print editions", 2));
    panel.appendChild(
      paragraph(
        "Create draft editions, activate them with an authorization reference, then move orders through approval, production batches, delivery, and resolution.",
        "muted small",
      ),
    );
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);

    var createForm = document.createElement("form");
    createForm.setAttribute("novalidate", "novalidate");
    var cardSelect = selectEl("card_definition_id", [], false);
    var code = inputEl("code", "text");
    var name = inputEl("name", "text");
    var price = inputEl("price", "text");
    price.setAttribute("inputmode", "decimal");
    var limit = inputEl("quantity_limit", "number", "20");
    var createSubmit = buttonEl("Create draft edition", "submit", "button-primary");
    createForm.appendChild(formField("Card", cardSelect));
    createForm.appendChild(formField("Edition code", code));
    createForm.appendChild(formField("Edition name", name));
    createForm.appendChild(formField("Price in DC", price));
    createForm.appendChild(formField("Quantity limit", limit));
    createForm.appendChild(createSubmit);

    var statusForm = document.createElement("form");
    statusForm.setAttribute("novalidate", "novalidate");
    var editionSelect = selectEl("edition_id", [], false);
    var status = selectEl(
      "status",
      [
        { value: "ACTIVE", label: "Activate production" },
        { value: "PAUSED", label: "Pause" },
        { value: "RETIRED", label: "Retire" },
      ],
      false,
    );
    var authorization = inputEl("authorization_reference", "text");
    var statusSubmit = buttonEl("Apply edition status", "submit", "button-primary");
    statusForm.appendChild(formField("Edition", editionSelect));
    statusForm.appendChild(formField("Status", status));
    statusForm.appendChild(
      formField("Authorization reference", authorization, "Required for activation."),
    );
    statusForm.appendChild(statusSubmit);

    var orderForm = document.createElement("form");
    orderForm.setAttribute("novalidate", "novalidate");
    var orderSelect = selectEl("order_id", [], false);
    var action = selectEl(
      "action",
      [
        { value: "APPROVE", label: "Approve" },
        { value: "BATCH", label: "Start batch" },
        { value: "READY", label: "Mark ready" },
        { value: "DELIVER", label: "Mark delivered" },
        { value: "CANCEL", label: "Cancel and refund" },
        { value: "REPRINT", label: "Authorize reprint" },
        { value: "REFUND", label: "Refund defect" },
      ],
      false,
    );
    var batch = inputEl("batch_code", "text");
    var note = textAreaEl("note", 2);
    var orderSubmit = buttonEl("Apply order action", "submit", "button-primary");
    orderForm.appendChild(formField("Order", orderSelect));
    orderForm.appendChild(formField("Action", action));
    orderForm.appendChild(formField("Batch code", batch, "Required for start batch."));
    orderForm.appendChild(formField("Resolution note", note));
    orderForm.appendChild(orderSubmit);

    var shipmentForm = document.createElement("form");
    shipmentForm.setAttribute("novalidate", "novalidate");
    var shipmentOrder = selectEl(
      "shipment_order_id",
      [{ value: "", label: "Select a ready or delivered order" }],
      false,
    );
    var carrier = inputEl("carrier", "text");
    var tracking = inputEl("tracking_number", "text");
    var externalReference = inputEl("external_order_reference", "text");
    var shipmentSubmit = buttonEl("Record shipment", "submit", "button-primary");
    shipmentForm.appendChild(formField("Order", shipmentOrder));
    shipmentForm.appendChild(formField("Carrier", carrier));
    shipmentForm.appendChild(formField("Tracking number", tracking));
    shipmentForm.appendChild(
      formField("External order reference", externalReference, "Optional."),
    );
    shipmentForm.appendChild(shipmentSubmit);

    var exportForm = document.createElement("form");
    exportForm.setAttribute("novalidate", "novalidate");
    var exportBatch = inputEl("export_batch_code", "text");
    var exportLink = linkEl("/api/v1/print/batches/", "Download batch CSV");
    exportForm.appendChild(
      formField("Batch code", exportBatch, "Exports the orders in a production batch as CSV."),
    );
    exportForm.appendChild(exportLink);

    panel.appendChild(createForm);
    panel.appendChild(statusForm);
    panel.appendChild(orderForm);
    panel.appendChild(shipmentForm);
    panel.appendChild(exportForm);
    body.appendChild(panel);

    function loadLists(): void {
      get<unknown>("/print/editions", function (error, data) {
        if (!error) {
          editions = readItems(data);
          clearChildren(editionSelect);
          var rows: string[][] = [];
          var index: number;
          for (index = 0; index < editions.length; index += 1) {
            var edition = editions[index];
            if (!isRecord(edition)) {
              continue;
            }
            var option = document.createElement("option");
            option.value = readString(edition, "id");
            option.textContent =
              readString(edition, "name") + " (" + humanize(readString(edition, "status")) + ")";
            editionSelect.appendChild(option);
            rows.push([
              readString(edition, "name"),
              readString(edition, "code"),
              readString(edition, "card_name"),
              formatDc(readNumber(edition, "price_minor")),
              humanize(readString(edition, "status")),
            ]);
          }
          clearChildren(list);
          list.appendChild(
            wrapTable(tableEl(["Edition", "Code", "Card", "Price", "Status"], rows)),
          );
        }
      });
      get<unknown>("/print/orders?limit=100", function (error, data) {
        if (!error) {
          orders = readItems(data);
          clearChildren(orderSelect);
          clearChildren(shipmentOrder);
          var blankShipment = document.createElement("option");
          blankShipment.value = "";
          blankShipment.textContent = "Select a ready or delivered order";
          shipmentOrder.appendChild(blankShipment);
          var firstBatch = "";
          var index: number;
          for (index = 0; index < orders.length; index += 1) {
            var order = orders[index];
            if (!isRecord(order)) {
              continue;
            }
            var orderId = readString(order, "id");
            var orderStatus = readString(order, "status");
            var orderBatch = readString(order, "batch_code");
            if (!firstBatch && orderBatch) {
              firstBatch = orderBatch;
            }
            var option = document.createElement("option");
            option.value = orderId;
            option.textContent =
              readString(order, "edition_name") +
              " / " +
              readString(order, "username") +
              " / " +
              humanize(orderStatus);
            orderSelect.appendChild(option);
            if (orderStatus === "READY" || orderStatus === "DELIVERED") {
              var shipmentOption = document.createElement("option");
              shipmentOption.value = orderId;
              shipmentOption.textContent = option.textContent;
              shipmentOrder.appendChild(shipmentOption);
            }
          }
          if (firstBatch && !exportBatch.value) {
            exportBatch.value = firstBatch;
            updateExportHref();
          }
        }
      });
      get<unknown>("/archive/cards?limit=200", function (error, data) {
        if (error) {
          return;
        }
        cards = readItems(data).filter(function (card) {
          return isRecord(card) && card["print_eligible"] === true;
        });
        clearChildren(cardSelect);
        var index: number;
        for (index = 0; index < cards.length; index += 1) {
          var card = cards[index];
          if (!isRecord(card)) {
            continue;
          }
          var option = document.createElement("option");
          option.value = readString(card, "id");
          option.textContent = readString(card, "name");
          cardSelect.appendChild(option);
        }
      });
    }

    createForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var codeText = code.value.trim();
      var nameText = name.value.trim();
      var priceValue = parseDc(price.value, true);
      var limitValue = parseInt(limit.value, 10);
      if (!cardSelect.value || !codeText || !nameText || !priceValue.ok || isNaN(limitValue)) {
        setNotice(
          notice,
          priceValue.ok ? "Enter a card, code, name, price, and limit." : priceValue.message,
          "error",
        );
        return;
      }
      createSubmit.disabled = true;
      post<unknown>(
        "/print/editions",
        {
          card_definition_id: cardSelect.value,
          code: codeText,
          name: nameText,
          price_minor: priceValue.value,
          quantity_limit: limitValue,
          design: {
            trimmed_mm: "63x88",
            bleed_mm: 3,
            orientation: "PORTRAIT",
            raster_dpi: 300,
          },
        },
        function (error) {
          createSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Draft print edition created.", "success");
          createForm.reset();
          limit.value = "20";
          loadLists();
        },
      );
    });

    statusForm.addEventListener("submit", function (event) {
      event.preventDefault();
      if (!editionSelect.value) {
        setNotice(notice, "Select an edition.", "error");
        return;
      }
      statusSubmit.disabled = true;
      post<unknown>(
        "/print/editions/" + encodeURIComponent(editionSelect.value) + "/status",
        {
          status: status.value,
          authorization_reference: authorization.value.trim(),
        },
        function (error) {
          statusSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Edition status updated.", "success");
          loadLists();
        },
      );
    });

    shipmentForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var id = shipmentOrder.value;
      var carrierText = carrier.value.trim();
      var trackingText = tracking.value.trim();
      if (!id) {
        setNotice(notice, "Select a ready or delivered print order.", "error");
        shipmentOrder.focus();
        return;
      }
      if (!carrierText || !trackingText) {
        setNotice(notice, "Enter the carrier and tracking number.", "error");
        (carrierText ? tracking : carrier).focus();
        return;
      }
      shipmentSubmit.disabled = true;
      post<unknown>(
        "/print/orders/" + encodeURIComponent(id) + "/shipment",
        {
          carrier: carrierText,
          tracking_number: trackingText,
          external_order_reference: externalReference.value.trim(),
        },
        function (error) {
          shipmentSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Shipment recorded.", "success");
          shipmentForm.reset();
          loadLists();
        },
      );
    });

    exportForm.addEventListener("submit", function (event) {
      event.preventDefault();
      exportLink.click();
    });

    function updateExportHref(): void {
      var batchCode = exportBatch.value.trim();
      if (batchCode) {
        exportLink.href =
          "/api/v1/print/batches/" + encodeURIComponent(batchCode) + "/export";
        exportLink.setAttribute("download", "print-batch-" + batchCode + ".csv");
      } else {
        exportLink.href = "/api/v1/print/batches/";
        exportLink.removeAttribute("download");
      }
    }

    exportBatch.addEventListener("input", updateExportHref);
    exportBatch.addEventListener("change", updateExportHref);

    exportLink.addEventListener("click", function (event) {
      if (!exportBatch.value.trim()) {
        event.preventDefault();
        setNotice(notice, "Enter a batch code to export.", "error");
        exportBatch.focus();
        return;
      }
      updateExportHref();
    });

    orderForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var id = orderSelect.value;
      if (!id) {
        setNotice(notice, "Select a print order.", "error");
        return;
      }
      var path = "/print/orders/" + encodeURIComponent(id);
      var body: { [key: string]: unknown } = {};
      if (action.value === "APPROVE") {
        path += "/approve";
      } else if (action.value === "BATCH") {
        path += "/batch";
        body["batch_code"] = batch.value.trim();
        if (!body["batch_code"]) {
          setNotice(notice, "Enter a batch code.", "error");
          return;
        }
      } else if (action.value === "READY") {
        path += "/ready";
      } else if (action.value === "DELIVER") {
        path += "/deliver";
        body["note"] = note.value.trim();
      } else if (action.value === "CANCEL") {
        path += "/cancel";
      } else if (action.value === "REPRINT" || action.value === "REFUND") {
        path += "/resolve";
        body["action"] = action.value;
        body["note"] = note.value.trim();
      }
      orderSubmit.disabled = true;
      post<unknown>(path, body, function (error) {
        orderSubmit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Print order updated.", "success");
        loadLists();
      });
    });

    loadLists();
  }

  setTab("editions");
}
