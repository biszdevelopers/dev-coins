import { generateIdempotencyKey, get, post } from "../core/api-client";
import { hasAnyRole } from "../core/application";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  selectEl,
  setNotice,
  showEmpty,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatUtc, humanize } from "../core/format";
import { isRecord, readItems, readNumber, readString } from "../core/json";
import { renderTabs } from "../core/tabs";
import type { TabItem } from "../core/tabs";
import { parseDc, requireText } from "../core/validation";

function dollars(cents: number): string {
  return "$" + (cents / 100).toFixed(2);
}

function usdInputValue(text: string): number {
  var value = Number(text.trim());
  if (!isFinite(value) || value <= 0) {
    return 0;
  }
  return Math.round(value * 100);
}

export function renderTreasury(container: HTMLElement): void {
  container.appendChild(heading("Treasury", 1));
  container.appendChild(
    paragraph(
      "The club shop sells real inventory for DC. Procurement records the separate USD budget, supplier, receipt, and inventory chain.",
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

  var shopItems: unknown[] = [];
  var orders: unknown[] = [];
  var procurementItems: unknown[] = [];
  var suppliers: unknown[] = [];
  var assets: unknown[] = [];
  var requests: unknown[] = [];

  function setTab(name: string): void {
    var names: Array<[string, string]> = [
      ["shop", "Shop"],
      ["orders", "My orders"],
      ["requests", "Requests"],
    ];
    if (admin) {
      names.push(["budget", "Budget"]);
      names.push(["procurement", "Procurement"]);
      names.push(["manage", "Manage shop"]);
    }
    var tabs: TabItem[] = [];
    names.forEach(function (pair) {
      tabs.push({ id: pair[0], label: pair[1] });
    });
    renderTabs(tabBar, body, "treasury", tabs, name, setTab);
    if (name === "shop") {
      loadShop();
    } else if (name === "orders") {
      loadOrders();
    } else if (name === "requests") {
      loadRequests();
    } else if (name === "budget") {
      loadBudget();
    } else if (name === "procurement") {
      loadProcurement();
    } else {
      loadShopManagement();
    }
  }

  function loadShop(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Club shop", 2));
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);

    var orderForm = document.createElement("form");
    orderForm.setAttribute("novalidate", "novalidate");
    var itemSelect = selectEl("item_id", [], false);
    var quantity = inputEl("quantity", "number", "1");
    quantity.setAttribute("min", "1");
    var submit = buttonEl("Place order", "submit", "button-primary");
    orderForm.appendChild(formField("Item", itemSelect));
    orderForm.appendChild(formField("Quantity", quantity));
    orderForm.appendChild(submit);
    panel.appendChild(orderForm);
    body.appendChild(panel);

    orderForm.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(notice, "", "error");
      var itemId = itemSelect.value;
      if (!itemId) {
        setNotice(notice, "The shop has no item selected.", "error");
        return;
      }
      var quantityValue = parseInt(quantity.value, 10);
      if (isNaN(quantityValue) || quantityValue < 1) {
        setNotice(notice, "Enter a positive quantity.", "error");
        quantity.focus();
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/shop/items/" + encodeURIComponent(itemId) + "/orders",
        { quantity: quantityValue },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Order reserved and DC transferred.", "success");
          orderForm.reset();
          quantity.value = "1";
          loadShop();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    showLoading(list, "Loading shop...");
    get<unknown>("/shop/items", function (error, data) {
      if (error) {
        showEmpty(list, "Could not load the shop.");
        setNotice(notice, error.message, "error");
        return;
      }
      shopItems = readItems(data);
      clearChildren(itemSelect);
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < shopItems.length; index += 1) {
        var item = shopItems[index];
        if (!isRecord(item)) {
          continue;
        }
        var available =
          readNumber(item, "quantity_available") -
          readNumber(item, "quantity_reserved");
        var option = document.createElement("option");
        option.value = readString(item, "id");
        option.textContent =
          readString(item, "title") + " (" + formatDc(readNumber(item, "price_minor")) + ")";
        itemSelect.appendChild(option);
        rows.push([
          readString(item, "title"),
          readString(item, "description"),
          readString(item, "condition"),
          formatDc(readNumber(item, "price_minor")),
          String(available),
        ]);
      }
      clearChildren(list);
      if (rows.length === 0) {
        list.appendChild(paragraph("No club inventory is listed for sale.", "muted"));
      } else {
        list.appendChild(
          wrapTable(tableEl(["Item", "Description", "Condition", "Price", "Available"], rows)),
        );
      }
    });
  }

  function loadOrders(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Shop orders", 2));
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);
    body.appendChild(panel);
    showLoading(list, "Loading orders...");
    get<unknown>("/shop/orders?limit=100", function (error, data) {
      if (error) {
        showEmpty(list, "Could not load orders.");
        setNotice(notice, error.message, "error");
        return;
      }
      orders = readItems(data);
      clearChildren(list);
      if (orders.length === 0) {
        list.appendChild(paragraph("No shop orders yet.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < orders.length; index += 1) {
        var order = orders[index];
        if (!isRecord(order)) {
          continue;
        }
        var actions = el("div", "table-actions");
        var orderId = readString(order, "id");
        var status = readString(order, "status");
        if (status === "RESERVED") {
          var confirm = buttonEl("Confirm delivery", "button");
          confirm.setAttribute("data-order-id", orderId);
          confirm.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-order-id");
            if (!id) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/shop/orders/" + encodeURIComponent(id) + "/confirm",
              { delivery_note: "Confirmed in the browser" },
              function (confirmError) {
                button.disabled = false;
                if (confirmError) {
                  setNotice(notice, confirmError.message, "error");
                  return;
                }
                setNotice(notice, "Delivery confirmed.", "success");
                loadOrders();
              },
            );
          });
          actions.appendChild(confirm);

          var cancel = buttonEl("Cancel", "button");
          cancel.setAttribute("data-order-id", orderId);
          cancel.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-order-id");
            if (!id) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/shop/orders/" + encodeURIComponent(id) + "/cancel",
              {},
              function (cancelError) {
                button.disabled = false;
                if (cancelError) {
                  setNotice(notice, cancelError.message, "error");
                  return;
                }
                setNotice(notice, "Order cancelled and DC refunded.", "success");
                loadOrders();
              },
            );
          });
          actions.appendChild(cancel);

          var dispute = buttonEl("Dispute", "button", "button-danger");
          dispute.setAttribute("data-order-id", orderId);
          dispute.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-order-id");
            if (!id) {
              return;
            }
            var reason = window.prompt("Describe the delivery problem:");
            if (!reason || reason.trim().length < 3) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/shop/orders/" + encodeURIComponent(id) + "/dispute",
              { reason: reason.trim() },
              function (disputeError) {
                button.disabled = false;
                if (disputeError) {
                  setNotice(notice, disputeError.message, "error");
                  return;
                }
                setNotice(notice, "Dispute opened for treasury review.", "success");
                loadOrders();
              },
            );
          });
          actions.appendChild(dispute);
        }
        if (status === "DISPUTED" && admin) {
          var refundOrder = buttonEl("Refund", "button", "button-danger");
          refundOrder.setAttribute("data-order-id", orderId);
          refundOrder.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-order-id");
            if (!id) {
              return;
            }
            if (!window.confirm("Refund this disputed order and return DC to the buyer?")) {
              return;
            }
            var note = window.prompt("Resolution note (optional):", "");
            if (note === null) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/shop/orders/" + encodeURIComponent(id) + "/resolve",
              { action: "REFUND", note: note.trim() },
              function (resolveError) {
                button.disabled = false;
                if (resolveError) {
                  setNotice(notice, resolveError.message, "error");
                  return;
                }
                setNotice(notice, "Disputed order refunded.", "success");
                loadOrders();
              },
            );
          });
          actions.appendChild(refundOrder);

          var completeOrder = buttonEl("Complete delivery", "button");
          completeOrder.setAttribute("data-order-id", orderId);
          completeOrder.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-order-id");
            if (!id) {
              return;
            }
            if (!window.confirm("Resolve this dispute by delivering the item and completing the order?")) {
              return;
            }
            var note = window.prompt("Resolution note (optional):", "");
            if (note === null) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/shop/orders/" + encodeURIComponent(id) + "/resolve",
              { action: "COMPLETE", note: note.trim() },
              function (resolveError) {
                button.disabled = false;
                if (resolveError) {
                  setNotice(notice, resolveError.message, "error");
                  return;
                }
                setNotice(notice, "Disputed order completed.", "success");
                loadOrders();
              },
            );
          });
          actions.appendChild(completeOrder);
        }
        rows.push([
          readString(order, "item_title"),
          String(readNumber(order, "quantity")),
          formatDc(readNumber(order, "total_minor")),
          humanize(status),
          formatUtc(readString(order, "created_at")),
          actions,
        ]);
      }
      list.appendChild(
        wrapTable(tableEl(["Item", "Quantity", "Total", "Status", "Created", "Actions"], rows)),
      );
    });
  }

  function loadRequests(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Member procurement requests", 2));
    var notice = alertBox();
    var list = el("div");
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var title = inputEl("title", "text");
    var description = textAreaEl("description", 3);
    var estimated = inputEl("estimated", "text");
    estimated.setAttribute("inputmode", "decimal");
    var submit = buttonEl("Submit request", "submit", "button-primary");
    form.appendChild(formField("Item", title));
    form.appendChild(formField("Why it helps", description));
    form.appendChild(formField("Estimated USD cost", estimated, "Optional planning estimate."));
    form.appendChild(submit);
    panel.appendChild(notice);
    panel.appendChild(form);
    panel.appendChild(list);
    body.appendChild(panel);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(notice, "", "error");
      var titleText = title.value.trim();
      var titleError = requireText(titleText, "an item", 200);
      if (titleError) {
        setNotice(notice, titleError, "error");
        title.focus();
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/treasury/requests",
        {
          title: titleText,
          description: description.value.trim(),
          estimated_cost_usd_cents: estimated.value.trim()
            ? usdInputValue(estimated.value)
            : 0,
        },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Request submitted.", "success");
          form.reset();
          loadRequests();
        },
      );
    });

    showLoading(list, "Loading requests...");
    get<unknown>("/treasury/requests?limit=100", function (error, data) {
      if (error) {
        showEmpty(list, "Could not load requests.");
        setNotice(notice, error.message, "error");
        return;
      }
      requests = readItems(data);
      clearChildren(list);
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < requests.length; index += 1) {
        var request = requests[index];
        if (!isRecord(request)) {
          continue;
        }
        var actions: string | HTMLElement = humanize(readString(request, "status"));
        if (admin && readString(request, "status") === "OPEN") {
          var decide = buttonEl("Decide", "button");
          decide.setAttribute("data-request-id", readString(request, "id"));
          decide.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-request-id");
            if (!id) {
              return;
            }
            var accepted = window.confirm("Accept this request? Choose Cancel to decline.");
            button.disabled = true;
            post<unknown>(
              "/treasury/requests/" + encodeURIComponent(id) + "/decide",
              {
                status: accepted ? "ACCEPTED" : "DECLINED",
                note: accepted ? "Included in planning" : "Declined by treasury",
              },
              function (error) {
                button.disabled = false;
                if (error) {
                  setNotice(notice, error.message, "error");
                  return;
                }
                loadRequests();
              },
            );
          });
          actions = decide;
        }
        rows.push([
          readString(request, "title"),
          readString(request, "username"),
          readString(request, "description"),
          readNumber(request, "estimated_cost_usd_cents")
            ? dollars(readNumber(request, "estimated_cost_usd_cents"))
            : "\u2014",
          humanize(readString(request, "status")),
          actions,
        ]);
      }
      if (rows.length === 0) {
        list.appendChild(paragraph("No requests yet.", "muted"));
      } else {
        list.appendChild(
          wrapTable(
            tableEl(
              ["Item", "Member", "Reason", "Estimate", "Status", "Action"],
              rows,
            ),
          ),
        );
      }
    });
  }

  function loadBudget(): void {
    if (!admin) {
      setTab("shop");
      return;
    }
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Procurement budget", 2));
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);
    body.appendChild(panel);
    showLoading(list, "Loading budget...");
    get<unknown>("/treasury/budget", function (error, data) {
      if (error) {
        showEmpty(list, "Could not load the budget.");
        setNotice(notice, error.message, "error");
        return;
      }
      clearChildren(list);
      var items = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          readString(item, "name"),
          dollars(readNumber(item, "budget_usd_cents")),
          dollars(readNumber(item, "committed_usd_cents")),
          dollars(readNumber(item, "spent_usd_cents")),
          dollars(readNumber(item, "remaining_usd_cents")),
        ]);
      }
      list.appendChild(
        wrapTable(tableEl(["Category", "Budget", "Committed", "Spent", "Remaining"], rows)),
      );
      list.appendChild(
        paragraph(
          "Total remaining: " +
            dollars(readNumber(data, "total_remaining_usd_cents")),
          "muted",
        ),
      );
    });
  }

  function loadProcurement(): void {
    if (!admin) {
      setTab("shop");
      return;
    }
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Procurement", 2));
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);

    var supplierForm = document.createElement("form");
    supplierForm.setAttribute("novalidate", "novalidate");
    var supplierName = inputEl("name", "text");
    var supplierContact = inputEl("contact", "text");
    var supplierSubmit = buttonEl("Add supplier", "submit", "button-primary");
    supplierForm.appendChild(formField("Supplier name", supplierName));
    supplierForm.appendChild(formField("Contact", supplierContact));
    supplierForm.appendChild(supplierSubmit);

    var createForm = document.createElement("form");
    createForm.setAttribute("novalidate", "novalidate");
    var category = selectEl(
      "category_code",
      [
        { value: "EQUIPMENT", label: "Equipment and electronics" },
        { value: "BOOKS", label: "Books and learning materials" },
        { value: "STATIONERY", label: "Everyday stationery" },
        { value: "REQUESTED", label: "Member-requested goods" },
        { value: "COLLECTIBLES", label: "Future physical collectibles" },
        { value: "CONTINGENCY", label: "Contingencies" },
      ],
      false,
    );
    var supplier = selectEl("supplier_id", [{ value: "", label: "No supplier" }], false);
    var title = inputEl("title", "text");
    var description = textAreaEl("description", 3);
    var quantity = inputEl("quantity", "number", "1");
    var estimate = inputEl("estimate", "text");
    estimate.setAttribute("inputmode", "decimal");
    var createSubmit = buttonEl("Submit proposal", "submit", "button-primary");
    createForm.appendChild(formField("Category", category));
    createForm.appendChild(formField("Supplier", supplier));
    createForm.appendChild(formField("Item", title));
    createForm.appendChild(formField("Description", description));
    createForm.appendChild(formField("Quantity", quantity));
    createForm.appendChild(formField("Estimated USD cost", estimate));
    createForm.appendChild(createSubmit);

    var actionForm = document.createElement("form");
    actionForm.setAttribute("novalidate", "novalidate");
    var procurementSelect = selectEl("procurement_id", [], false);
    var action = selectEl(
      "action",
      [
        { value: "APPROVE", label: "Approve" },
        { value: "ORDER", label: "Mark ordered" },
        { value: "RECEIVE", label: "Receive" },
        { value: "CANCEL", label: "Cancel" },
      ],
      false,
    );
    var actual = inputEl("actual", "text");
    actual.setAttribute("inputmode", "decimal");
    var receipt = inputEl("receipt", "text");
    var reason = textAreaEl("reason", 2);
    var actionSubmit = buttonEl("Apply action", "submit", "button-primary");
    actionForm.appendChild(formField("Procurement", procurementSelect));
    actionForm.appendChild(formField("Action", action));
    actionForm.appendChild(formField("Actual USD cost", actual, "Required for receive."));
    actionForm.appendChild(formField("Receipt reference", receipt, "Required for receive."));
    actionForm.appendChild(formField("Reason", reason, "Required for cancel."));
    actionForm.appendChild(actionSubmit);

    panel.appendChild(supplierForm);
    panel.appendChild(createForm);
    panel.appendChild(actionForm);
    body.appendChild(panel);

    function loadLists(): void {
      showLoading(list, "Loading procurement...");
      get<unknown>("/treasury/procurement?limit=100", function (error, data) {
        if (error) {
          showEmpty(list, "Could not load procurement.");
          setNotice(notice, error.message, "error");
          return;
        }
        procurementItems = readItems(data);
        clearChildren(procurementSelect);
        clearChildren(list);
        var rows: string[][] = [];
        var index: number;
        for (index = 0; index < procurementItems.length; index += 1) {
          var item = procurementItems[index];
          if (!isRecord(item)) {
            continue;
          }
          var option = document.createElement("option");
          option.value = readString(item, "id");
          option.textContent = readString(item, "title") + " (" + humanize(readString(item, "status")) + ")";
          procurementSelect.appendChild(option);
          rows.push([
            readString(item, "title"),
            humanize(readString(item, "category_code")),
            readString(item, "supplier_name"),
            String(readNumber(item, "quantity")),
            dollars(readNumber(item, "estimated_cost_usd_cents")),
            humanize(readString(item, "status")),
          ]);
        }
        list.appendChild(
          wrapTable(
            tableEl(
              ["Item", "Category", "Supplier", "Quantity", "Estimate", "Status"],
              rows,
            ),
          ),
        );
      });
      get<unknown>("/treasury/suppliers", function (error, data) {
        if (error) {
          return;
        }
        suppliers = readItems(data);
        clearChildren(supplier);
        var blank = document.createElement("option");
        blank.value = "";
        blank.textContent = "No supplier";
        supplier.appendChild(blank);
        var index: number;
        for (index = 0; index < suppliers.length; index += 1) {
          if (!isRecord(suppliers[index])) {
            continue;
          }
          var option = document.createElement("option");
          option.value = readString(suppliers[index], "id");
          option.textContent = readString(suppliers[index], "name");
          supplier.appendChild(option);
        }
      });
    }

    supplierForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var name = supplierName.value.trim();
      if (!name) {
        setNotice(notice, "Enter a supplier name.", "error");
        return;
      }
      supplierSubmit.disabled = true;
      post<unknown>(
        "/treasury/suppliers",
        { name: name, contact: supplierContact.value.trim() },
        function (error) {
          supplierSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          supplierForm.reset();
          setNotice(notice, "Supplier recorded.", "success");
          loadLists();
        },
      );
    });

    createForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var titleText = title.value.trim();
      var quantityValue = parseInt(quantity.value, 10);
      var cents = usdInputValue(estimate.value);
      if (!titleText || isNaN(quantityValue) || quantityValue < 1 || !cents) {
        setNotice(notice, "Enter an item, positive quantity, and estimated cost.", "error");
        return;
      }
      createSubmit.disabled = true;
      post<unknown>(
        "/treasury/procurement",
        {
          category_code: category.value,
          supplier_id: supplier.value,
          title: titleText,
          description: description.value.trim(),
          quantity: quantityValue,
          estimated_cost_usd_cents: cents,
        },
        function (error) {
          createSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          createForm.reset();
          setNotice(notice, "Procurement proposal submitted.", "success");
          loadLists();
        },
      );
    });

    actionForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var id = procurementSelect.value;
      if (!id) {
        setNotice(notice, "Select a procurement proposal.", "error");
        return;
      }
      var path = "/treasury/procurement/" + encodeURIComponent(id);
      var body: { [key: string]: unknown } = {};
      if (action.value === "APPROVE") {
        path += "/approve";
        body["note"] = reason.value.trim();
      } else if (action.value === "ORDER") {
        path += "/order";
      } else if (action.value === "RECEIVE") {
        path += "/receive";
        body["actual_cost_usd_cents"] = usdInputValue(actual.value);
        body["receipt_reference"] = receipt.value.trim();
        if (!body["actual_cost_usd_cents"] || !body["receipt_reference"]) {
          setNotice(notice, "Enter the actual cost and receipt reference.", "error");
          return;
        }
      } else {
        path += "/cancel";
        body["reason"] = reason.value.trim();
        if (String(body["reason"]).length < 3) {
          setNotice(notice, "Enter a cancellation reason.", "error");
          return;
        }
      }
      actionSubmit.disabled = true;
      post<unknown>(path, body, function (error) {
        actionSubmit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Procurement updated.", "success");
        loadLists();
      });
    });

    loadLists();
  }

  function loadShopManagement(): void {
    if (!admin) {
      setTab("shop");
      return;
    }
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Manage shop inventory", 2));
    var notice = alertBox();
    var list = el("div");
    panel.appendChild(notice);
    panel.appendChild(list);

    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var assetSelect = selectEl("asset_id", [], false);
    var title = inputEl("title", "text");
    var description = textAreaEl("description", 3);
    var condition = inputEl("condition", "text");
    var price = inputEl("price", "text");
    price.setAttribute("inputmode", "decimal");
    var quantity = inputEl("quantity", "number", "1");
    var submit = buttonEl("List item", "submit", "button-primary");
    form.appendChild(formField("Asset", assetSelect));
    form.appendChild(formField("Shop title", title));
    form.appendChild(formField("Description", description));
    form.appendChild(formField("Condition", condition));
    form.appendChild(formField("Price in DC", price));
    form.appendChild(formField("Quantity", quantity));
    form.appendChild(submit);

    var withdrawForm = document.createElement("form");
    withdrawForm.setAttribute("novalidate", "novalidate");
    var itemSelect = selectEl("item_id", [], false);
    var withdraw = buttonEl("Withdraw listing", "submit", "button-danger");
    withdrawForm.appendChild(formField("Active listing", itemSelect));
    withdrawForm.appendChild(withdraw);

    panel.appendChild(form);
    panel.appendChild(withdrawForm);
    body.appendChild(panel);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var titleText = title.value.trim();
      var priceValue = parseDc(price.value, true);
      var quantityValue = parseInt(quantity.value, 10);
      if (!assetSelect.value || !titleText || !priceValue.ok || isNaN(quantityValue) || quantityValue < 1) {
        setNotice(
          notice,
          priceValue.ok
            ? "Enter an asset, title, price, and quantity."
            : priceValue.message,
          "error",
        );
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/shop/items",
        {
          asset_id: assetSelect.value,
          title: titleText,
          description: description.value.trim(),
          condition: condition.value.trim(),
          price_minor: priceValue.value,
          quantity: quantityValue,
        },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Item listed.", "success");
          form.reset();
          quantity.value = "1";
          loadManagementLists();
        },
      );
    });

    withdrawForm.addEventListener("submit", function (event) {
      event.preventDefault();
      if (!itemSelect.value) {
        setNotice(notice, "Select a listing.", "error");
        return;
      }
      withdraw.disabled = true;
      post<unknown>(
        "/shop/items/" + encodeURIComponent(itemSelect.value) + "/withdraw",
        {},
        function (error) {
          withdraw.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Listing withdrawn.", "success");
          loadManagementLists();
        },
      );
    });

    function loadManagementLists(): void {
      get<unknown>("/shop/items", function (error, data) {
        if (!error) {
          clearChildren(itemSelect);
          var items = readItems(data);
          var rows: string[][] = [];
          var index: number;
          for (index = 0; index < items.length; index += 1) {
            var item = items[index];
            if (!isRecord(item)) {
              continue;
            }
            var option = document.createElement("option");
            option.value = readString(item, "id");
            option.textContent = readString(item, "title");
            itemSelect.appendChild(option);
            rows.push([
              readString(item, "title"),
              formatDc(readNumber(item, "price_minor")),
              String(readNumber(item, "quantity_available")),
              String(readNumber(item, "quantity_reserved")),
            ]);
          }
          clearChildren(list);
          list.appendChild(
            wrapTable(tableEl(["Listing", "Price", "Available", "Reserved"], rows)),
          );
        }
      });
      get<unknown>("/assets?limit=200", function (error, data) {
        if (error) {
          return;
        }
        assets = readItems(data);
        clearChildren(assetSelect);
        var index: number;
        for (index = 0; index < assets.length; index += 1) {
          var asset = assets[index];
          if (!isRecord(asset)) {
            continue;
          }
          var option = document.createElement("option");
          option.value = readString(asset, "id");
          option.textContent =
            readString(asset, "name") +
            " (qty " +
            String(readNumber(asset, "quantity")) +
            ")";
          assetSelect.appendChild(option);
        }
      });
    }

    loadManagementLists();
  }

  setTab("shop");
}
