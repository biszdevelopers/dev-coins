import { get, post } from "../core/api-client";
import { getSession, hasAnyRole } from "../core/application";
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
  showEmpty,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatUtc, humanize, truncate } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import { parseDc } from "../core/validation";

export function renderServices(container: HTMLElement): void {
  container.appendChild(heading("Service marketplace", 1));
  container.appendChild(
    paragraph(
      "Offer an educational or technical service with a defined scope, deliverable, price, and completion conditions. Payment is held in escrow until the buyer confirms completion.",
      "muted",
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
  orderPanel.appendChild(ordersBody);
  container.appendChild(orderPanel);

  function loadListings(): void {
    showLoading(listingsBody, "Loading service listings...");
    get<unknown>("/services/listings", function (error, data) {
      if (error) {
        showEmpty(listingsBody, "Could not load service listings.");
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
            if (!id || !window.confirm("Place this service order and hold the DC in escrow?")) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/services/listings/" + encodeURIComponent(id) + "/orders",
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
          });
          actions.appendChild(order);
        }
        if (status === "OPEN" && provider === username) {
          var cancel = buttonEl("Cancel", "button", "button-danger");
          cancel.setAttribute("data-listing-id", readString(item, "id"));
          cancel.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-listing-id");
            if (!id || !window.confirm("Cancel this service listing?")) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/services/listings/" + encodeURIComponent(id) + "/cancel",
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
        showEmpty(ordersBody, "Could not load service orders.");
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
            actionButton("Deliver", id, "/deliver", { note: "Delivered." }, loadOrders),
          );
        }
        if (status === "DELIVERED" && buyer === username) {
          actions.appendChild(actionButton("Confirm", id, "/complete", {}, loadOrders));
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
            var reason = window.prompt("Describe the problem (at least 20 characters):");
            if (!reason || reason.trim().length < 20) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/services/orders/" + encodeURIComponent(targetOrderId) + "/dispute",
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
            ),
          );
          actions.appendChild(
            actionButton(
              "Refund",
              id,
              "/resolve",
              { decision: "REFUND", note: "The completion conditions were not met." },
              loadOrders,
            ),
          );
        }
        rows.push([
          readString(item, "title"),
          buyer,
          provider,
          formatDc(item["amount_minor"] as number),
          humanize(status),
          formatUtc(readString(item, "created_at")),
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
  ): HTMLButtonElement {
    var button = buttonEl(label, "button");
    button.addEventListener("click", function () {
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
