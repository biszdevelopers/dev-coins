import { get, post } from "../core/api-client";
import { getSession, hasAnyRole } from "../core/application";
import { confirmAction, promptForText } from "../core/dialogs";
import type { DialogOptions } from "../core/dialogs";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  setNotice,
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatLocalWithUtc, humanize, truncate } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import { parseDc } from "../core/validation";

export function renderServices(container: HTMLElement): void {
  container.appendChild(heading("Service marketplace", 1));
  container.appendChild(
    paragraph(
      "Offer an educational or technical service with a defined scope, deliverable, price, and completion conditions. Payment is held in escrow until the buyer confirms completion: escrow means the system keeps the buyer's DC safe until the buyer confirms or a dispute is resolved.",
      "muted",
    ),
  );
  container.appendChild(
    paragraph(
      "To offer a service, describe what you will do, what you will deliver, and how the buyer can tell it is complete. Buyers order from your listing; you mark delivery, then the buyer confirms before escrow releases the DC.",
      "muted small",
    ),
  );

  var notice = alertBox();
  container.appendChild(notice);
  var listingsBody = el("div");
  var ordersBody = el("div");
  var session = getSession();
  var username = session && session.member ? session.member.username : "";
  var canResolve = hasAnyRole(["ADMIN", "EVALUATOR"]);

  var listingForm = document.createElement("form");
  listingForm.setAttribute("novalidate", "novalidate");
  var title = inputEl("title", "text");
  var scope = textAreaEl("scope", 2);
  var deliverable = textAreaEl("deliverable", 2);
  var conditions = textAreaEl("completion_conditions", 2);
  var price = inputEl("price", "text", "50");
  price.setAttribute("inputmode", "decimal");
  var attested = inputEl("policy_attested", "checkbox");
  var submitListing = buttonEl("Publish service", "submit", "button-primary");
  listingForm.appendChild(formField("Title", title));
  listingForm.appendChild(formField("Scope", scope));
  listingForm.appendChild(formField("Deliverable", deliverable));
  listingForm.appendChild(formField("Completion conditions", conditions));
  listingForm.appendChild(formField("Price in DC", price));
  listingForm.appendChild(
    formField(
      "Policy attestation",
      attested,
      "The service must not complete graded schoolwork, involve unsafe conduct, harassment, or inappropriate work.",
    ),
  );
  listingForm.appendChild(submitListing);
  container.appendChild(listingForm);

  var listingPanel = el("div", "panel");
  listingPanel.appendChild(heading("Listings", 2));
  listingPanel.appendChild(listingsBody);
  container.appendChild(listingPanel);

  var orderPanel = el("div", "panel");
  orderPanel.appendChild(heading("Orders", 2));
  orderPanel.appendChild(
    paragraph(
      "Providers mark work delivered; buyers confirm completion to release escrow. Either side can open a dispute, which an administrator or evaluator resolves.",
      "muted small",
    ),
  );
  orderPanel.appendChild(ordersBody);
  container.appendChild(orderPanel);

  function loadListings(): void {
    showLoading(listingsBody, "Loading service listings...");
    get<unknown>("/services/listings", function (error, data) {
      if (error) {
        showError(
          listingsBody,
          "Could not load service listings.",
          function () {
            setNotice(notice, "", "error");
            loadListings();
          },
          "/guide/services.html",
        );
        setNotice(notice, error.message, "error");
        return;
      }
      var items = readItems(data);
      clearChildren(listingsBody);
      if (items.length === 0) {
        listingsBody.appendChild(paragraph("No services are listed.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var actions = el("div");
        var status = readString(item, "status");
        var provider = readString(item, "provider");
        if (status === "OPEN" && provider !== username) {
          var order = buttonEl("Order", "button");
          order.setAttribute("data-listing-id", readString(item, "id"));
          order.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-listing-id");
            if (!id) {
              return;
            }
            var listingId = id;
            confirmAction(
              {
                title: "Place this service order?",
                message: "Your DC is held in escrow while the provider completes the work. It is released to the provider when you confirm completion.",
                confirmLabel: "Order service",
                cancelLabel: "Not now",
              },
              function () {
                button.disabled = true;
                post<unknown>(
                  "/services/listings/" + encodeURIComponent(listingId) + "/orders",
                  {},
                  function (orderError) {
                    button.disabled = false;
                    if (orderError) {
                      setNotice(notice, orderError.message, "error");
                      return;
                    }
                    setNotice(notice, "Order placed and DC held in escrow.", "success");
                    loadListings();
                    loadOrders();
                  },
                );
              },
            );
          });
          actions.appendChild(order);
        }
        if (status === "OPEN" && provider === username) {
          var cancel = buttonEl("Cancel", "button", "button-danger");
          cancel.setAttribute("data-listing-id", readString(item, "id"));
          cancel.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-listing-id");
            if (!id) {
              return;
            }
            var cancelListingId = id;
            confirmAction(
              {
                title: "Cancel this service listing?",
                message: "The listing stops accepting new orders and is removed from open listings. Orders already placed are not affected.",
                confirmLabel: "Cancel listing",
                cancelLabel: "Keep listing",
                tone: "danger",
              },
              function () {
                button.disabled = true;
                post<unknown>(
                  "/services/listings/" + encodeURIComponent(cancelListingId) + "/cancel",
                  {},
                  function (cancelError) {
                    button.disabled = false;
                    if (cancelError) {
                      setNotice(notice, cancelError.message, "error");
                      return;
                    }
                    setNotice(notice, "Listing cancelled.", "success");
                    loadListings();
                  },
                );
              },
            );
          });
          actions.appendChild(cancel);
        }
        rows.push([
          readString(item, "title"),
          provider,
          truncate(readString(item, "scope"), 80),
          formatDc(item["price_minor"] as number),
          humanize(status),
          actions,
        ]);
      }
      listingsBody.appendChild(
        wrapTable(
          tableEl(
            ["Service", "Provider", "Scope", "Price", "Status", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  function loadOrders(): void {
    showLoading(ordersBody, "Loading service orders...");
    get<unknown>("/services/orders", function (error, data) {
      if (error) {
        showError(
          ordersBody,
          "Could not load service orders.",
          function () {
            setNotice(notice, "", "error");
            loadOrders();
          },
          "/guide/services.html",
        );
        setNotice(notice, error.message, "error");
        return;
      }
      var items = readItems(data);
      clearChildren(ordersBody);
      if (items.length === 0) {
        ordersBody.appendChild(paragraph("No service orders are recorded.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var actions = el("div");
        var status = readString(item, "status");
        var buyer = readString(item, "buyer");
        var provider = readString(item, "provider");
        var id = readString(item, "id");
        if (status === "HELD" && provider === username) {
          actions.appendChild(
            actionButton("Deliver", id, "/deliver", { note: "Delivered." }, loadOrders, {
              title: "Mark this order as delivered?",
              message: "The buyer will be notified to review the work and confirm completion.",
              confirmLabel: "Mark delivered",
            }),
          );
        }
        if (status === "DELIVERED" && buyer === username) {
          actions.appendChild(
            actionButton("Confirm", id, "/complete", {}, loadOrders, {
              title: "Confirm completion and release escrow?",
              message: "The DC held in escrow is released to the provider. This cannot be undone.",
              confirmLabel: "Release payment",
            }),
          );
        }
        if (
          (status === "HELD" || status === "DELIVERED") &&
          (buyer === username || provider === username)
        ) {
          var dispute = buttonEl("Dispute", "button", "button-danger");
          dispute.setAttribute("data-order-id", id);
          dispute.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var targetOrderId = button.getAttribute("data-order-id");
            if (!targetOrderId) {
              return;
            }
            var disputedOrderId = targetOrderId;
            promptForText(
              {
                title: "Open a service dispute",
                message: "Explain the problem with this order. A clear description of at least 20 characters helps the reviewer decide what went wrong.",
                confirmLabel: "Open dispute",
                tone: "danger",
                fields: [
                  {
                    name: "reason",
                    label: "What went wrong",
                    type: "textarea",
                    required: true,
                    minLength: 20,
                    hint: "At least 20 characters.",
                  },
                ],
              },
              function (reason) {
                if (!reason || reason.trim().length < 20) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/services/orders/" + encodeURIComponent(disputedOrderId) + "/dispute",
                  { reason: reason.trim() },
                  function (disputeError) {
                    button.disabled = false;
                    if (disputeError) {
                      setNotice(notice, disputeError.message, "error");
                      return;
                    }
                    setNotice(notice, "Dispute opened.", "success");
                    loadOrders();
                  },
                );
              },
            );
          });
          actions.appendChild(dispute);
        }
        if (status === "DISPUTED" && canResolve) {
          actions.appendChild(
            actionButton(
              "Release",
              id,
              "/resolve",
              { decision: "RELEASE", note: "The completion conditions were met." },
              loadOrders,
              {
                title: "Release escrow to the provider?",
                message: "This resolves the dispute in the provider's favor and pays out the escrowed DC. The buyer is not refunded.",
                confirmLabel: "Release payment",
              },
            ),
          );
          actions.appendChild(
            actionButton(
              "Refund",
              id,
              "/resolve",
              { decision: "REFUND", note: "The completion conditions were not met." },
              loadOrders,
              {
                title: "Refund escrow to the buyer?",
                message: "This resolves the dispute in the buyer's favor and returns the escrowed DC. The provider is not paid.",
                confirmLabel: "Refund buyer",
                tone: "danger",
              },
            ),
          );
        }
        rows.push([
          readString(item, "title"),
          buyer,
          provider,
          formatDc(item["amount_minor"] as number),
          humanize(status),
          formatLocalWithUtc(readString(item, "created_at")),
          actions,
        ]);
      }
      ordersBody.appendChild(
        wrapTable(
          tableEl(
            ["Service", "Buyer", "Provider", "Amount", "Status", "Created", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  function actionButton(
    label: string,
    orderId: string,
    suffix: string,
    body: Record<string, unknown>,
    reload: () => void,
    dialog?: DialogOptions,
  ): HTMLButtonElement {
    var button = buttonEl(label, "button");
    button.addEventListener("click", function () {
      function submit(): void {
        button.disabled = true;
        post<unknown>(
          "/services/orders/" + encodeURIComponent(orderId) + suffix,
          body,
          function (error) {
            button.disabled = false;
            if (error) {
              setNotice(notice, error.message, "error");
              return;
            }
            setNotice(notice, label + " recorded.", "success");
            reload();
          },
        );
      }
      if (dialog) {
        confirmAction(dialog, submit);
      } else {
        submit();
      }
    });
    return button;
  }

  listingForm.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!attested.checked) {
      setNotice(notice, "Confirm the policy attestation before publishing.", "error");
      return;
    }
    var priceResult = parseDc(price.value, false);
    if (!priceResult.ok) {
      setNotice(notice, priceResult.message, "error");
      price.focus();
      return;
    }
    submitListing.disabled = true;
    post<unknown>(
      "/services/listings",
      {
        title: title.value.trim(),
        scope: scope.value.trim(),
        deliverable: deliverable.value.trim(),
        completion_conditions: conditions.value.trim(),
        price_minor: priceResult.value,
        policy_attested: true,
      },
      function (error) {
        submitListing.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Service listing published.", "success");
        listingForm.reset();
        price.value = "50";
        loadListings();
      },
    );
  });

  loadListings();
  loadOrders();
}
