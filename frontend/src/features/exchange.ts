import { del, generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import { hasRole } from "../core/application";
import { confirmAction } from "../core/dialogs";
import {
  alertBox,
  appendAll,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  setNotice,
  showEmpty,
  showError,
  showLoading,
  tableEl,
  wrapTable,
} from "../core/dom";
import {
  formatDc,
  formatInteger,
  formatLocalWithUtc,
  formatUsd,
  formatUtc,
  humanize,
} from "../core/format";
import { termInfo } from "../core/labels";
import { readItems, readNumber, readString } from "../core/json";
import type { BookLevel, Holding, Market, OrderBook } from "../core/models";
import { parseDc, parsePositiveInteger, readField } from "../core/validation";

interface MarketList {
  items?: Market[];
}

var pollTimer: number | null = null;

function stopPolling(): void {
  if (pollTimer !== null) {
    window.clearInterval(pollTimer);
    pollTimer = null;
  }
}

export function leaveMarkets(): void {
  stopPolling();
}

function renderLevels(levels: BookLevel[] | undefined): HTMLElement {
  var body = el("div");
  var rows: string[][] = [];
  var items = levels ? levels : [];
  var limit = items.length > 20 ? 20 : items.length;
  var index: number;
  for (index = 0; index < limit; index += 1) {
    var level = items[index];
    if (!level) {
      continue;
    }
    rows.push([formatDc(level.price), formatInteger(level.quantity)]);
  }
  body.appendChild(wrapTable(tableEl(["Price", "Quantity"], rows)));
  return body;
}

export function renderMarkets(container: HTMLElement): void {
  stopPolling();

  container.appendChild(heading("Markets", 1));
  container.appendChild(
    paragraph("Browse markets, see the order book, and place buy or sell orders.", "muted"),
  );
  container.appendChild(
    paragraph(
      "Orders are limit orders: you set the highest price you will pay when buying, or the lowest price you will accept when selling. Prices are in DC (DevCoins). Open buy orders hold DC and open sell orders reserve units until they fill or are cancelled.",
      "muted small",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var listPanel = el("div", "panel");
  listPanel.appendChild(heading("Available markets", 2));
  var listBody = el("div");
  listPanel.appendChild(listBody);
  container.appendChild(listPanel);

  var detail = el("div");
  container.appendChild(detail);

  var selected: Market | null = null;
  var bookBody = el("div");
  var bookStatus = paragraph("", "muted small");
  bookStatus.setAttribute("role", "status");
  var tradesBody = el("div");
  var holdingsBody = el("div");
  var ordersBody = el("div");
  var bookLoading = false;
  var tradesLoading = false;

  function selectedId(): string {
    return selected ? selected.id : "";
  }

  function loadBook(quiet: boolean): void {
    var id = selectedId();
    if (!id || bookLoading) {
      return;
    }
    bookLoading = true;
    if (!quiet) {
      showLoading(bookBody, "Loading order book...");
    }
    get<OrderBook>("/markets/" + encodeURIComponent(id) + "/book", function (error, data) {
      bookLoading = false;
      if (!selected || selected.id !== id) {
        return;
      }
      if (error) {
        if (!quiet) {
          showError(
            bookBody,
            "Could not load the order book.",
            function () {
              loadBook(false);
            },
            "/guide/markets.html",
          );
        }
        bookStatus.textContent = "Auto-refresh failed: " + error.message;
        return;
      }
      if (!data) {
        showEmpty(bookBody, "No order book data.");
        return;
      }
      clearChildren(bookBody);
      bookBody.appendChild(
        paragraph(
          "Last price: " + formatDc(data.last_price) + " | Average traded price (VWAP): " + formatDc(data.vwap),
          "muted",
        ),
      );
      var vwapInfo = termInfo("VWAP");
      if (vwapInfo) {
        bookBody.appendChild(paragraph(vwapInfo.description, "muted small"));
      }
      bookBody.appendChild(
        paragraph("Bids are offers to buy and asks are offers to sell, best price first.", "muted small"),
      );
      bookBody.appendChild(heading("Bids", 3));
      bookBody.appendChild(renderLevels(data.bids));
      bookBody.appendChild(heading("Asks", 3));
      bookBody.appendChild(renderLevels(data.asks));
      bookStatus.textContent = "Updated " + formatUtc(new Date().toISOString()) + ".";
    });
  }

  function loadTrades(quiet: boolean): void {
    var id = selectedId();
    if (!id || tradesLoading) {
      return;
    }
    tradesLoading = true;
    if (!quiet) {
      showLoading(tradesBody, "Loading recent trades...");
    }
    get<unknown>(
      withQuery("/markets/" + encodeURIComponent(id) + "/trades", [["limit", 10]]),
      function (error, data) {
        tradesLoading = false;
        if (!selected || selected.id !== id) {
          return;
        }
        if (error) {
          if (!quiet) {
            showError(
              tradesBody,
              "Could not load recent trades.",
              function () {
                loadTrades(false);
              },
              "/guide/markets.html",
            );
          }
          return;
        }
        var items = readItems(data);
        if (items.length === 0) {
          showEmpty(tradesBody, "No trades yet.");
          return;
        }
        var rows: string[][] = [];
        var index: number;
        for (index = 0; index < items.length; index += 1) {
          var trade = items[index];
          rows.push([
            formatUtc(readString(trade, "created_at")),
            formatDc(readNumber(trade, "price")),
            formatInteger(readNumber(trade, "quantity")),
          ]);
        }
        clearChildren(tradesBody);
        tradesBody.appendChild(wrapTable(tableEl(["Time", "Price", "Quantity"], rows)));
      },
    );
  }

  function loadHoldings(): void {
    var id = selectedId();
    if (!id) {
      return;
    }
    showLoading(holdingsBody, "Loading holdings...");
    get<Holding>("/markets/" + encodeURIComponent(id) + "/holdings", function (error, data) {
      if (!selected || selected.id !== id) {
        return;
      }
      if (error) {
        showError(
          holdingsBody,
          "Could not load your holdings.",
          function () {
            loadHoldings();
          },
          "/guide/markets.html",
        );
        return;
      }
      var quantity = data && typeof data.quantity !== "undefined" ? data.quantity : 0;
      clearChildren(holdingsBody);
      holdingsBody.appendChild(paragraph("Your holdings: " + formatInteger(quantity) + (quantity === 1 ? " unit." : " units.")));
    });
  }

  function loadOrders(): void {
    var id = selectedId();
    if (!id) {
      return;
    }
    showLoading(ordersBody, "Loading your orders...");
    get<unknown>(withQuery("/orders", [["mine", 1]]), function (error, data) {
      if (!selected || selected.id !== id) {
        return;
      }
      if (error) {
        showError(
          ordersBody,
          "Could not load your orders.",
          function () {
            loadOrders();
          },
          "/guide/markets.html",
        );
        return;
      }
      var items = readItems(data);
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var order = items[index];
        var marketId = readString(order, "market_id");
        if (marketId && marketId !== id) {
          continue;
        }
        var status = readString(order, "status");
        var orderId = readString(order, "id");
        var action: HTMLElement;
        if ((status === "OPEN" || status === "PARTIAL") && orderId) {
          var cancel = buttonEl("Cancel order", "button", "button-danger");
          cancel.setAttribute("data-order-id", orderId);
          cancel.setAttribute("aria-label", "Cancel order " + orderId);
          cancel.addEventListener("click", function () {
            var target = this as HTMLButtonElement;
            var cancelId = target.getAttribute("data-order-id");
            if (!cancelId) {
              return;
            }
            var orderToCancel = cancelId;
            confirmAction(
              {
                title: "Cancel this order?",
                message: "The open part of the order is cancelled. Any DC held for it or units reserved for it are returned to you.",
                confirmLabel: "Cancel order",
                cancelLabel: "Keep order",
                tone: "danger",
              },
              function () {
                target.disabled = true;
                del<unknown>("/orders/" + encodeURIComponent(orderToCancel), function (cancelError) {
                  target.disabled = false;
                  if (cancelError) {
                    setNotice(sectionError, cancelError.message, "error");
                    return;
                  }
                  setNotice(sectionError, "Order cancelled.", "success");
                  loadOrders();
                  loadBook(true);
                  loadHoldings();
                });
              },
            );
          });
          action = cancel;
        } else {
          action = el("span");
        }
        rows.push([
          humanize(readString(order, "side")),
          formatDc(readNumber(order, "price")),
          formatInteger(readNumber(order, "quantity")),
          formatInteger(readNumber(order, "remaining")),
          humanize(status),
          formatLocalWithUtc(readString(order, "created_at")),
          action,
        ]);
      }
      clearChildren(ordersBody);      if (rows.length === 0) {
        ordersBody.appendChild(paragraph("You have no open orders in this market.", "muted"));
        return;
      }
      ordersBody.appendChild(
        wrapTable(
          tableEl(["Side", "Price", "Quantity", "Remaining", "Status", "Created", "Action"], rows),
        ),
      );
    });
  }

  function buildOrderForm(side: string, id: string): HTMLElement {
    var panel = el("div", "panel");
    if (side === "SELL") {
      panel.className = "panel last";
    }
    panel.appendChild(heading(side === "BUY" ? "Buy units" : "Sell units", 3));
    panel.appendChild(
      paragraph(
        side === "BUY"
          ? "A buy order holds price x quantity in DC until it fills or you cancel it. It fills at the best available asking price."
          : "A sell order reserves the units you offer until it fills or you cancel it. It fills at the best available bid price.",
        "muted small",
      ),
    );
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var feedback = alertBox();
    var price = inputEl("price", "text");
    price.setAttribute("inputmode", "decimal");
    var quantity = inputEl("quantity", "text");
    quantity.setAttribute("inputmode", "numeric");
    var submit = buttonEl(
      side === "BUY" ? "Place buy order" : "Place sell order",
      "submit",
      "button-primary",
    );

    form.appendChild(formField("Price", price, "Price per unit in DC, for example 12.50."));
    form.appendChild(formField("Quantity", quantity, "Whole units, for example 3."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var parsedPrice = parseDc(readField(form, "price"), false);
      if (!parsedPrice.ok) {
        setNotice(feedback, parsedPrice.message, "error");
        price.focus();
        return;
      }
      var parsedQuantity = parsePositiveInteger(readField(form, "quantity"));
      if (!parsedQuantity.ok) {
        setNotice(feedback, parsedQuantity.message, "error");
        quantity.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Placing...";
      post<{ id?: string }>(
        "/orders",
        {
          market_id: id,
          side: side,
          price: parsedPrice.value,
          quantity: parsedQuantity.value,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Order placed.", "success");
          form.reset();
          loadBook(true);
          loadTrades(true);
          loadOrders();
          loadHoldings();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    return panel;
  }

  function buildTreasuryForm(id: string): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Treasury order", 3));
    panel.appendChild(
      paragraph(
        "Market administrators and DMC members can add liquidity to this market.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var price = inputEl("price", "text");
    price.setAttribute("inputmode", "decimal");
    var quantity = inputEl("quantity", "text");
    quantity.setAttribute("inputmode", "numeric");
    var submit = buttonEl("Submit treasury order", "submit");
    form.appendChild(formField("Price", price, "DC per unit."));
    form.appendChild(formField("Quantity", quantity, "Whole units."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var parsedPrice = parseDc(readField(form, "price"), false);
      if (!parsedPrice.ok) {
        setNotice(feedback, parsedPrice.message, "error");
        price.focus();
        return;
      }
      var parsedQuantity = parsePositiveInteger(readField(form, "quantity"));
      if (!parsedQuantity.ok) {
        setNotice(feedback, parsedQuantity.message, "error");
        quantity.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Submitting...";
      post<unknown>(
        "/markets/" + encodeURIComponent(id) + "/treasury-orders",
        { price: parsedPrice.value, quantity: parsedQuantity.value },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Treasury order submitted.", "success");
          form.reset();
          loadBook(true);
          loadTrades(true);
          loadOrders();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
    return panel;
  }

  function buildAllocationForm(id: string): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Allocate market units", 3));
    panel.appendChild(
      paragraph(
        "Market administrators and DMC members can allocate treasury-held units to a member.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var memberUsername = inputEl("member_username", "text");
    memberUsername.setAttribute("autocomplete", "off");
    var quantity = inputEl("quantity", "text");
    quantity.setAttribute("inputmode", "numeric");
    var submit = buttonEl("Allocate units", "submit", "button-primary");
    form.appendChild(formField("Member username", memberUsername));
    form.appendChild(formField("Quantity", quantity, "Whole units."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var usernameText = readField(form, "member_username").trim();
      if (!usernameText) {
        setNotice(feedback, "Enter a member username.", "error");
        memberUsername.focus();
        return;
      }
      var parsedQuantity = parsePositiveInteger(readField(form, "quantity"));
      if (!parsedQuantity.ok) {
        setNotice(feedback, parsedQuantity.message, "error");
        quantity.focus();
        return;
      }
      var allocationQuantity = parsedQuantity.value;
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Allocating...";
      post<unknown>(
        "/markets/" + encodeURIComponent(id) + "/allocations",
        { member_username: usernameText, quantity: allocationQuantity },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(
            feedback,
            "Allocated " + String(allocationQuantity) + " units to " + usernameText + ".",
            "success",
          );
          form.reset();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
    return panel;
  }

  function renderDetail(): void {
    clearChildren(detail);
    bookLoading = false;
    tradesLoading = false;
    if (!selected) {
      detail.appendChild(
        paragraph("Select a market to view its order book and place orders.", "muted"),
      );
      return;
    }
    var id = selected.id;
    detail.appendChild(heading(selected.title, 2));
    var meta: string[] = [];
    if (selected.code) {
      meta.push("Code: " + selected.code);
    }
    if (selected.category) {
      meta.push("Category: " + selected.category);
    }
    if (typeof selected.reference_usd_cents !== "undefined") {
      meta.push("Reference value: " + formatUsd(selected.reference_usd_cents));
    }
    meta.push("Status: " + (selected.active === false ? "Inactive" : "Active"));
    detail.appendChild(paragraph(meta.join(" | "), "muted"));

    var bookPanel = el("div", "panel");
    bookPanel.appendChild(heading("Order book", 3));
    bookPanel.appendChild(bookBody);
    bookPanel.appendChild(bookStatus);

    var tradesPanel = el("div", "panel");
    tradesPanel.appendChild(heading("Recent trades", 3));
    tradesPanel.appendChild(tradesBody);

    var accountPanel = el("div", "panel");
    accountPanel.appendChild(heading("Your position", 3));
    accountPanel.appendChild(holdingsBody);
    var ordersHeading = heading("Your orders", 3);
    accountPanel.appendChild(ordersHeading);
    accountPanel.appendChild(ordersBody);

    var forms = el("div", "split");
    forms.appendChild(buildOrderForm("BUY", id));
    forms.appendChild(buildOrderForm("SELL", id));

    appendAll(detail, [bookPanel, tradesPanel, accountPanel, forms]);

    if (hasRole("DMC_MEMBER")) {
      detail.appendChild(buildAllocationForm(id));
      detail.appendChild(buildTreasuryForm(id));
    }

    bookStatus.textContent = "Loading...";
    loadBook(false);
    loadTrades(false);
    loadHoldings();
    loadOrders();
  }

  function selectMarket(market: Market): void {
    selected = market;
    renderDetail();
  }

  function renderMarketList(markets: Market[]): void {
    clearChildren(listBody);
    if (markets.length === 0) {
      listBody.appendChild(paragraph("No markets are available.", "muted"));
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < markets.length; index += 1) {
      var market = markets[index];
      if (!market) {
        continue;
      }
      var select = buttonEl("View market", "button");
      select.setAttribute("data-market-id", market.id);
      select.setAttribute("aria-label", "View market " + market.title);
      select.addEventListener("click", function () {
        var button = this as HTMLButtonElement;
        var marketId = button.getAttribute("data-market-id");
        if (!marketId) {
          return;
        }
        var found: Market | null = null;
        var searchIndex: number;
        for (searchIndex = 0; searchIndex < markets.length; searchIndex += 1) {
          var current = markets[searchIndex];
          if (current && current.id === marketId) {
            found = current;
            break;
          }
        }
        if (found) {
          selectMarket(found);
        }
      });
      rows.push([
        market.title,
        market.code ? market.code : "\u2014",
        market.category ? humanize(market.category) : "\u2014",
        typeof market.reference_usd_cents === "undefined"
          ? "\u2014"
          : formatUsd(market.reference_usd_cents),
        market.active === false ? "Inactive" : "Active",
        select,
      ]);
    }
    listBody.appendChild(
      wrapTable(
        tableEl(["Market", "Code", "Category", "Reference value", "Status", "Action"], rows),
      ),
    );
  }

  function loadMarkets(): void {
    showLoading(listBody, "Loading markets...");
    get<MarketList>("/markets", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showError(
          listBody,
          "Could not load markets.",
          function () {
            setNotice(sectionError, "", "error");
            loadMarkets();
          },
          "/guide/markets.html",
        );
        return;
      }
      var markets = data && data.items ? data.items : [];
      renderMarketList(markets);
      if (markets.length > 0) {
        var first = markets[0];
        if (first) {
          selectMarket(first);
        }
      } else {
        renderDetail();
      }
    });
  }

  // WebSocket events refresh this view immediately; this is a slow fallback.
  pollTimer = window.setInterval(function () {
    if (!selected) {
      return;
    }
    loadBook(true);
    loadTrades(true);
  }, 60000);

  loadMarkets();
  renderDetail();
}

