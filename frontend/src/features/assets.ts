import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import { featureEnabled, getSession, hasAnyRole, hasRole } from "../core/application";
import {
  alertBox,
  buttonEl,
  checkboxField,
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
import { formatDc, formatInteger, formatUsd, formatUtc, humanize, toNumber } from "../core/format";
import type { Numeric } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import type { Asset, Auction, AuctionDetail } from "../core/models";
import {
  parseDc,
  parseDateTimeLocal,
  parseNonNegativeInteger,
  parsePositiveInteger,
  parseUsd,
  readChecked,
  readField,
  requireText,
} from "../core/validation";

interface AssetList {
  items?: Asset[];
  total?: Numeric;
}

var conditionOptions = [
  { value: "NEW", label: "NEW" },
  { value: "LIKE_NEW", label: "LIKE_NEW" },
  { value: "USED_EXCELLENT", label: "USED_EXCELLENT" },
  { value: "USED_GOOD", label: "USED_GOOD" },
  { value: "USED_FAIR", label: "USED_FAIR" },
  { value: "FOR_PARTS", label: "FOR_PARTS" },
];

function assetMeta(asset: Asset): string {
  var meta: string[] = [];
  meta.push("Category: " + humanize(asset.category));
  if (asset.condition_grade) {
    meta.push("Condition: " + humanize(asset.condition_grade));
  }
  if (typeof asset.quantity !== "undefined") {
    meta.push("Quantity: " + formatInteger(asset.quantity));
  }
  if (asset.status) {
    meta.push("Status: " + humanize(asset.status));
  }
  if (asset.custodian) {
    meta.push("Custodian: " + asset.custodian);
  }
  if (asset.location) {
    meta.push("Location: " + asset.location);
  }
  return meta.join(" | ");
}

function auctionLabel(record: unknown): string {
  var direct = readString(record, "asset_name");
  if (!direct) {
    direct = readString(record, "title");
  }
  if (direct) {
    return direct;
  }
  if (isRecord(record)) {
    var asset = record["asset"];
    if (isRecord(asset)) {
      var name = readString(asset, "name");
      if (name) {
        return name;
      }
    }
  }
  var id = readString(record, "id");
  return id ? "Auction " + id : "Auction";
}

export function renderAssets(container: HTMLElement): void {
  container.appendChild(heading("Assets and auctions", 1));
  container.appendChild(
    paragraph("Club inventory, valuations, acquisitions, and asset auctions.", "muted"),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var canAddAssets = hasAnyRole(["DMC_MEMBER", "ADMIN"]);
  var canValueAssets = hasAnyRole(["DMC_MEMBER", "EVALUATOR"]);
  var canAcquire = hasRole("DMC_MEMBER");
  var auctionsEnabled = featureEnabled("auction");
  var canCloseAuctions = auctionsEnabled && hasAnyRole(["DMC_MEMBER", "MARKET_ADMIN"]);
  var canCreateAuctions = auctionsEnabled && hasRole("DMC_MEMBER");

  container.appendChild(heading("Inventory", 2));
  var inventoryPanel = el("div", "panel");
  var inventoryBody = el("div");
  inventoryPanel.appendChild(inventoryBody);
  container.appendChild(inventoryPanel);

  var assetNotice = alertBox();
  container.appendChild(assetNotice);
  var assetDetail = el("div");
  container.appendChild(assetDetail);

  var selectedAssetId = "";
  var assets: Asset[] = [];

  function findAsset(id: string): Asset | null {
    var index: number;
    for (index = 0; index < assets.length; index += 1) {
      var asset = assets[index];
      if (asset && asset.id === id) {
        return asset;
      }
    }
    return null;
  }

  function buildValuationForm(assetId: string): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Record a valuation", 3));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var value = inputEl("usd_value_cents", "text");
    value.setAttribute("inputmode", "decimal");
    var method = inputEl("method", "text");
    var condition = selectEl("condition_grade", conditionOptions);
    var evidence = textAreaEl("evidence", 3);
    var submit = buttonEl("Save valuation", "submit", "button-primary");

    form.appendChild(formField("Value in USD", value, "For example 1250.00."));
    form.appendChild(formField("Method", method, "For example: comparable sales, appraisal. Up to 50 characters."));
    form.appendChild(formField("Condition grade", condition));
    form.appendChild(formField("Evidence", evidence, "Required."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var parsedValue = parseUsd(readField(form, "usd_value_cents"), true);
      if (!parsedValue.ok) {
        setNotice(feedback, parsedValue.message, "error");
        value.focus();
        return;
      }
      var methodText = readField(form, "method").trim();
      var methodError = requireText(methodText, "a valuation method", 50);
      if (methodError) {
        setNotice(feedback, methodError, "error");
        method.focus();
        return;
      }
      var evidenceText = readField(form, "evidence");
      var evidenceError = requireText(evidenceText, "evidence", 8000);
      if (evidenceError) {
        setNotice(feedback, evidenceError, "error");
        evidence.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Saving...";
      post<unknown>(
        "/assets/" + encodeURIComponent(assetId) + "/valuations",
        {
          usd_value_cents: parsedValue.value,
          method: methodText,
          condition_grade: readField(form, "condition_grade"),
          evidence: evidenceText,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(assetNotice, "Valuation recorded.", "success");
          form.reset();
          loadAssets();
        },
      );
    });
    return panel;
  }

  function renderAssetDetail(asset: Asset): void {
    clearChildren(assetDetail);
    assetDetail.appendChild(heading(asset.name, 2));
    assetDetail.appendChild(paragraph(assetMeta(asset), "muted"));
    if (asset.description) {
      assetDetail.appendChild(paragraph(asset.description, "pre-wrap"));
    }
    var values = el("div", "panel");
    values.appendChild(
      paragraph(
        "Fair market value: " +
          formatUsd(asset.fair_market_value_usd_cents) +
          " | Acquisition cost: " +
          formatUsd(asset.acquisition_cost_usd_cents),
      ),
    );
    assetDetail.appendChild(values);
    if (canValueAssets) {
      assetDetail.appendChild(buildValuationForm(asset.id));
    }
  }

  function selectAsset(id: string): void {
    selectedAssetId = id;
    setNotice(assetNotice, "", "error");
    var asset = findAsset(id);
    if (asset) {
      renderAssetDetail(asset);
    } else {
      showEmpty(assetDetail, "Asset not found.");
    }
  }

  function renderInventory(items: Asset[]): void {
    clearChildren(inventoryBody);
    if (items.length === 0) {
      inventoryBody.appendChild(paragraph("No assets in inventory.", "muted"));
      clearChildren(assetDetail);
      selectedAssetId = "";
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var asset = items[index];
      if (!asset) {
        continue;
      }
      var select = buttonEl("Select", "button");
      select.setAttribute("data-asset-id", asset.id);
      select.setAttribute("aria-label", "Select asset " + asset.name);
      select.addEventListener("click", function (event) {
        var target = event.currentTarget as HTMLButtonElement;
        var assetId = target.getAttribute("data-asset-id");
        if (assetId) {
          selectAsset(assetId);
        }
      });
      rows.push([
        asset.name,
        humanize(asset.category),
        asset.condition_grade ? humanize(asset.condition_grade) : "\u2014",
        formatInteger(asset.quantity),
        asset.status ? humanize(asset.status) : "\u2014",
        formatUsd(asset.fair_market_value_usd_cents),
        asset.custodian ? asset.custodian : "\u2014",
        select,
      ]);
    }
    inventoryBody.appendChild(
      wrapTable(
        tableEl(
          [
            "Name",
            "Category",
            "Condition",
            "Quantity",
            "Status",
            "Fair value",
            "Custodian",
            "Action",
          ],
          rows,
        ),
      ),
    );
  }

  function loadAssets(): void {
    showLoading(inventoryBody, "Loading assets...");
    get<AssetList>(withQuery("/assets", [["limit", 200]]), function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(inventoryBody, "Could not load assets.");
        if (canCreateAuctions) {
          showEmpty(auctionCreateHost, "Could not load assets for auction creation.");
        }
        return;
      }
      var items = data && data.items ? data.items : [];
      assets = items;
      renderInventory(items);
      if (canCreateAuctions) {
        renderAuctionCreateForm(items);
      }
      if (items.length === 0) {
        return;
      }
      var selected = selectedAssetId ? findAsset(selectedAssetId) : null;
      if (!selected) {
        var first = items[0];
        if (first) {
          selectedAssetId = first.id;
          selected = first;
        }
      }
      if (selected) {
        renderAssetDetail(selected);
      }
    });
  }

  function buildAddAssetForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Add an asset", 2));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var name = inputEl("name", "text");
    var description = textAreaEl("description", 3);
    var category = inputEl("category", "text");
    var condition = selectEl("condition_grade", conditionOptions);
    var quantity = inputEl("quantity", "text");
    quantity.setAttribute("inputmode", "numeric");
    var custodian = inputEl("custodian", "text");
    var location = inputEl("location", "text");
    var fairValue = inputEl("fair_market_value_usd_cents", "text");
    fairValue.setAttribute("inputmode", "decimal");
    var submit = buttonEl("Add asset", "submit", "button-primary");

    form.appendChild(formField("Name", name));
    form.appendChild(formField("Description", description));
    form.appendChild(formField("Category", category));
    form.appendChild(formField("Condition grade", condition));
    form.appendChild(formField("Quantity", quantity, "Whole number."));
    form.appendChild(formField("Custodian", custodian));
    form.appendChild(formField("Location", location));
    form.appendChild(formField("Fair market value", fairValue, "USD amount."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var nameText = readField(form, "name");
      var nameError = requireText(nameText, "an asset name", 200);
      if (nameError) {
        setNotice(feedback, nameError, "error");
        name.focus();
        return;
      }
      var categoryText = readField(form, "category");
      var categoryError = requireText(categoryText, "a category", 100);
      if (categoryError) {
        setNotice(feedback, categoryError, "error");
        category.focus();
        return;
      }
      var parsedQuantity = parsePositiveInteger(readField(form, "quantity"));
      if (!parsedQuantity.ok) {
        setNotice(feedback, parsedQuantity.message, "error");
        quantity.focus();
        return;
      }
      var parsedValue = parseUsd(readField(form, "fair_market_value_usd_cents"), true);
      if (!parsedValue.ok) {
        setNotice(feedback, parsedValue.message, "error");
        fairValue.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Adding...";
      post<unknown>(
        "/assets",
        {
          name: nameText,
          description: readField(form, "description"),
          category: categoryText,
          condition_grade: readField(form, "condition_grade"),
          quantity: parsedQuantity.value,
          custodian: readField(form, "custodian"),
          location: readField(form, "location"),
          fair_market_value_usd_cents: parsedValue.value,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Asset added.", "success");
          form.reset();
          loadAssets();
        },
      );
    });

    return panel;
  }

  function buildAcquisitionForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Acquire an asset", 2));
    panel.appendChild(
      paragraph(
        "Council members can buy member-owned assets into club inventory using DC.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var seller = inputEl("seller_username", "text");
    var proposal = selectEl("proposal_id", [{ value: "", label: "Loading proposals..." }]);
    var name = inputEl("asset_name", "text");
    var category = inputEl("asset_category", "text");
    var condition = selectEl("condition_grade", conditionOptions);
    var quantity = inputEl("quantity", "text");
    quantity.setAttribute("inputmode", "numeric");
    var custodian = inputEl("custodian", "text");
    var location = inputEl("location", "text");
    var value = inputEl("usd_value_cents", "text");
    value.setAttribute("inputmode", "decimal");
    var haircut = inputEl("haircut_bps", "text");
    haircut.setAttribute("inputmode", "numeric");
    var procurement = checkboxField(
      "Procurement purchase (draws on the procurement budget)",
      "procurement",
      false,
    );
    var evidence = textAreaEl("evidence", 3);
    var submit = buttonEl("Acquire asset", "submit", "button-primary");

    form.appendChild(formField("Seller username", seller));
    form.appendChild(
      formField(
        "Approved acquisition proposal",
        proposal,
        "Create and approve an ASSET_ACQUISITION proposal before recording the purchase.",
      ),
    );
    form.appendChild(formField("Asset name", name));
    form.appendChild(formField("Category", category));
    form.appendChild(formField("Condition grade", condition));
    form.appendChild(formField("Quantity", quantity, "Whole number."));
    form.appendChild(formField("Custodian", custodian));
    form.appendChild(formField("Location", location));
    form.appendChild(formField("USD value", value, "USD amount before haircut."));
    form.appendChild(formField("Haircut", haircut, "Basis points, 0 to 5000. Defaults to 1000."));
    form.appendChild(procurement);
    form.appendChild(formField("Evidence", evidence, "Required."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    get<unknown>("/governance/proposals?status=APPROVED", function (error, data) {
      clearChildren(proposal);
      if (error) {
        proposal.appendChild(new Option("Could not load proposals", ""));
        return;
      }
      var items = readItems(data);
      var found = 0;
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item) || readString(item, "kind") !== "ASSET_ACQUISITION") {
          continue;
        }
        var id = readString(item, "id");
        if (!id) {
          continue;
        }
        found += 1;
        proposal.appendChild(
          new Option(
            readString(item, "title") +
              " \u2014 " +
              formatDc(readString(item, "amount")),
            id,
          ),
        );
      }
      if (found === 0) {
        proposal.appendChild(new Option("No approved acquisition proposals", ""));
      }
    });

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var sellerText = readField(form, "seller_username").trim();
      var sellerError = requireText(sellerText, "a seller username", 100);
      if (sellerError) {
        setNotice(feedback, sellerError, "error");
        seller.focus();
        return;
      }
      var proposalId = proposal.value;
      if (!proposalId) {
        setNotice(feedback, "Select an approved acquisition proposal.", "error");
        proposal.focus();
        return;
      }
      var nameText = readField(form, "asset_name");
      var nameError = requireText(nameText, "an asset name", 200);
      if (nameError) {
        setNotice(feedback, nameError, "error");
        name.focus();
        return;
      }
      var categoryText = readField(form, "asset_category");
      var categoryError = requireText(categoryText, "a category", 100);
      if (categoryError) {
        setNotice(feedback, categoryError, "error");
        category.focus();
        return;
      }
      var parsedQuantity = parsePositiveInteger(readField(form, "quantity"));
      if (!parsedQuantity.ok) {
        setNotice(feedback, parsedQuantity.message, "error");
        quantity.focus();
        return;
      }
      var parsedValue = parseUsd(readField(form, "usd_value_cents"), false);
      if (!parsedValue.ok) {
        setNotice(feedback, parsedValue.message, "error");
        value.focus();
        return;
      }
      var parsedHaircut = parseNonNegativeInteger(
        readField(form, "haircut_bps").trim() ? readField(form, "haircut_bps") : "1000",
      );
      if (!parsedHaircut.ok || parsedHaircut.value > 5000) {
        setNotice(
          feedback,
          parsedHaircut.ok
            ? "Haircut must be between 0 and 5000 basis points."
            : parsedHaircut.message,
          "error",
        );
        haircut.focus();
        return;
      }
      var evidenceText = readField(form, "evidence");
      var evidenceError = requireText(evidenceText, "evidence", 8000);
      if (evidenceError) {
        setNotice(feedback, evidenceError, "error");
        evidence.focus();
        return;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Acquiring...";
      post<unknown>(
        "/assets/acquisitions",
        {
          proposal_id: proposalId,
          seller_username: sellerText,
          asset: {
            name: nameText,
            category: categoryText,
            condition_grade: readField(form, "condition_grade"),
            quantity: parsedQuantity.value,
            custodian: readField(form, "custodian"),
            location: readField(form, "location"),
          },
          usd_value_cents: parsedValue.value,
          haircut_bps: parsedHaircut.value,
          procurement: readChecked(form, "procurement"),
          evidence: evidenceText,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Asset acquired.", "success");
          form.reset();
          loadAssets();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    return panel;
  }

  if (canAddAssets) {
    container.appendChild(buildAddAssetForm());
  }
  if (canAcquire) {
    container.appendChild(buildAcquisitionForm());
  }

  var auctionCreateNotice = alertBox();
  var auctionCreateHost = el("div");
  var auctionPanel = el("div", "panel");
  var auctionBody = el("div");
  auctionPanel.appendChild(auctionBody);
  var auctionNotice = alertBox();
  var auctionDetail = el("div");
  if (auctionsEnabled) {
    container.appendChild(heading("Auctions", 2));
    if (canCreateAuctions) {
      container.appendChild(auctionCreateNotice);
      container.appendChild(auctionCreateHost);
    }
    container.appendChild(auctionPanel);
    container.appendChild(auctionNotice);
    container.appendChild(auctionDetail);
  }

  var selectedAuctionId = "";

  function renderAuctionCreateForm(items: Asset[]): void {
    clearChildren(auctionCreateHost);
    var eligible: Asset[] = [];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var asset = items[index];
      if (
        asset &&
        asset.ownership_status === "CLUB" &&
        asset.status === "IN_INVENTORY" &&
        toNumber(asset.quantity) === 1
      ) {
        eligible.push(asset);
      }
    }
    if (eligible.length === 0) {
      auctionCreateHost.appendChild(
        paragraph("No single-quantity club-owned inventory is available to auction.", "muted"),
      );
      return;
    }
    var panel = el("div", "panel");
    panel.appendChild(heading("Create an auction", 2));
    panel.appendChild(
      paragraph(
        "Only single-quantity club-owned inventory can be auctioned. The end time must be at least five minutes in the future.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var options: Array<{ value: string; label: string }> = [];
    for (index = 0; index < eligible.length; index += 1) {
      var eligibleAsset = eligible[index];
      if (!eligibleAsset) {
        continue;
      }
      options.push({
        value: eligibleAsset.id,
        label:
          eligibleAsset.name +
          " (" +
          humanize(eligibleAsset.category) +
          ", " +
          (eligibleAsset.condition_grade
            ? humanize(eligibleAsset.condition_grade)
            : "unknown condition") +
          ")",
      });
    }
    var assetSelect = selectEl("asset_id", options);
    var reserve = inputEl("reserve_price", "text");
    reserve.setAttribute("inputmode", "decimal");
    var increment = inputEl("min_increment", "text", "1.00");
    increment.setAttribute("inputmode", "decimal");
    var endsAt = inputEl("ends_at", "datetime-local");
    var submit = buttonEl("Create auction", "submit", "button-primary");

    form.appendChild(formField("Asset", assetSelect));
    form.appendChild(formField("Reserve price", reserve, "DC amount."));
    form.appendChild(formField("Minimum increment", increment, "DC amount."));
    form.appendChild(formField("Ends at", endsAt, "Local date and time."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);
    auctionCreateHost.appendChild(panel);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var assetId = readField(form, "asset_id");
      if (!assetId) {
        setNotice(feedback, "Select an asset.", "error");
        assetSelect.focus();
        return;
      }
      var parsedReserve = parseDc(readField(form, "reserve_price"), false);
      if (!parsedReserve.ok) {
        setNotice(feedback, parsedReserve.message, "error");
        reserve.focus();
        return;
      }
      var parsedIncrement = parseDc(readField(form, "min_increment"), false);
      if (!parsedIncrement.ok) {
        setNotice(feedback, parsedIncrement.message, "error");
        increment.focus();
        return;
      }
      var parsedEndsAt = parseDateTimeLocal(readField(form, "ends_at"), true);
      if (!parsedEndsAt.ok || !parsedEndsAt.value) {
        setNotice(
          feedback,
          parsedEndsAt.ok ? "Enter an auction end time." : parsedEndsAt.message,
          "error",
        );
        endsAt.focus();
        return;
      }
      if (new Date(parsedEndsAt.value).getTime() < Date.now() + 5 * 60 * 1000) {
        setNotice(feedback, "End time must be at least five minutes from now.", "error");
        endsAt.focus();
        return;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Creating...";
      post<unknown>(
        "/auctions",
        {
          asset_id: assetId,
          reserve_price: parsedReserve.value,
          min_increment: parsedIncrement.value,
          ends_at: parsedEndsAt.value,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(auctionCreateNotice, "Auction created.", "success");
          form.reset();
          loadAuctions();
          loadAssets();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
  }

  function buildBidForm(auctionId: string): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Place a bid", 3));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var amount = inputEl("amount", "text");
    amount.setAttribute("inputmode", "decimal");
    var submit = buttonEl("Place bid", "submit", "button-primary");
    form.appendChild(formField("Bid amount", amount, "DC amount."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var parsed = parseDc(readField(form, "amount"), false);
      if (!parsed.ok) {
        setNotice(feedback, parsed.message, "error");
        amount.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Bidding...";
      post<unknown>(
        "/auctions/" + encodeURIComponent(auctionId) + "/bids",
        { amount: parsed.value },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(auctionNotice, "Bid placed.", "success");
          form.reset();
          refreshAuctions();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
    return panel;
  }

  function buildAuctionActions(auction: Auction): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Auction actions", 3));
    var toolbar = el("div", "toolbar");
    var current = getSession();
    var username = current && current.member ? current.member.username : "";
    var winner = readString(auction, "winner_username");
    var isWinner = !!winner && winner === username;
    var canResolveDispute =
      auction.status === "PENDING_RECEIPT" &&
      !!winner &&
      !isWinner &&
      hasAnyRole(["ADMIN", "DMC_MEMBER"]);

    if (auction.status === "OPEN" && canCloseAuctions) {
      var close = buttonEl("Close auction", "button", "button-danger");
      close.addEventListener("click", function () {
        if (!window.confirm("Close this auction now?")) {
          return;
        }
        close.disabled = true;
        post<unknown>(
          "/auctions/" + encodeURIComponent(auction.id) + "/close",
          null,
          function (error) {
            close.disabled = false;
            if (error) {
              setNotice(auctionNotice, error.message, "error");
              return;
            }
            setNotice(auctionNotice, "Auction closed.", "success");
            refreshAuctions();
          },
        );
      });
      toolbar.appendChild(close);
    }

    if (auction.status === "PENDING_RECEIPT" && isWinner) {
      var confirm = buttonEl("Confirm receipt", "button", "button-primary");
      confirm.addEventListener("click", function () {
        if (!window.confirm("Confirm receipt and settle this auction?")) {
          return;
        }
        confirm.disabled = true;
        post<unknown>(
          "/auctions/" + encodeURIComponent(auction.id) + "/confirm",
          null,
          function (error) {
            confirm.disabled = false;
            if (error) {
              setNotice(auctionNotice, error.message, "error");
              return;
            }
            setNotice(auctionNotice, "Auction settled.", "success");
            refreshAuctions();
          },
        );
      });
      toolbar.appendChild(confirm);
    }

    panel.appendChild(toolbar);

    if (auction.status === "PENDING_RECEIPT" && isWinner) {
      var feedback = alertBox();
      var form = document.createElement("form");
      form.setAttribute("novalidate", "novalidate");
      var reason = textAreaEl("reason", 3);
      var submit = buttonEl("Open dispute", "submit", "button-danger");
      form.appendChild(formField("Dispute reason", reason));
      form.appendChild(submit);
      panel.appendChild(feedback);
      panel.appendChild(form);

      form.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(feedback, "", "error");
        var reasonText = readField(form, "reason");
        var reasonError = requireText(reasonText, "a dispute reason", 2000);
        if (reasonError) {
          setNotice(feedback, reasonError, "error");
          reason.focus();
          return;
        }
        submit.disabled = true;
        post<unknown>(
          "/auctions/" + encodeURIComponent(auction.id) + "/dispute",
          { reason: reasonText },
          function (error) {
            submit.disabled = false;
            if (error) {
              setNotice(feedback, error.message, "error");
              return;
            }
            setNotice(auctionNotice, "Dispute opened.", "success");
            form.reset();
            refreshAuctions();
          },
        );
      });
    }

    if (canResolveDispute) {
      var resolveFeedback = alertBox();
      var resolveForm = document.createElement("form");
      resolveForm.setAttribute("novalidate", "novalidate");
      var resolution = selectEl("resolution", [
        { value: "RESOLVED_BUYER", label: "Resolve for buyer (refund and fail auction)" },
        { value: "RESOLVED_SELLER", label: "Resolve for seller (settle auction)" },
      ]);
      var notes = textAreaEl("notes", 3);
      var resolveSubmit = buttonEl("Resolve dispute", "submit", "button-danger");
      resolveForm.appendChild(formField("Resolution", resolution));
      resolveForm.appendChild(formField("Resolution notes", notes, "Required."));
      resolveForm.appendChild(resolveSubmit);
      panel.appendChild(resolveFeedback);
      panel.appendChild(resolveForm);
      resolveForm.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(resolveFeedback, "", "error");
        var notesText = readField(resolveForm, "notes");
        var notesError = requireText(notesText, "resolution notes", 4000);
        if (notesError) {
          setNotice(resolveFeedback, notesError, "error");
          notes.focus();
          return;
        }
        resolveSubmit.disabled = true;
        post<unknown>(
          "/auctions/" + encodeURIComponent(auction.id) + "/resolve-dispute",
          { resolution: readField(resolveForm, "resolution"), notes: notesText },
          function (error) {
            resolveSubmit.disabled = false;
            if (error) {
              setNotice(resolveFeedback, error.message, "error");
              return;
            }
            setNotice(auctionNotice, "Dispute resolved.", "success");
            resolveForm.reset();
            refreshAuctions();
          },
        );
      });
    }

    return panel;
  }

  function renderAuctionDetail(data: AuctionDetail): void {
    clearChildren(auctionDetail);
    var auction = data.auction;
    if (!auction) {
      showEmpty(auctionDetail, "Auction not found.");
      return;
    }
    var title = data.asset && data.asset.name ? data.asset.name : "Auction";
    auctionDetail.appendChild(heading(title, 3));
    var meta: string[] = [];
    meta.push("Status: " + humanize(auction.status));
    meta.push("Reserve: " + formatDc(auction.reserve_price));
    meta.push("Minimum increment: " + formatDc(auction.min_increment));
    meta.push("Ends: " + formatUtc(auction.ends_at));
    if (typeof auction.winning_bid !== "undefined" && auction.winning_bid !== null) {
      meta.push("Winning bid: " + formatDc(auction.winning_bid));
    }
    if (auction.winner_username) {
      meta.push("Winner: " + auction.winner_username);
    }
    auctionDetail.appendChild(paragraph(meta.join(" | "), "muted"));

    if (data.asset) {
      var assetPanel = el("div", "panel");
      assetPanel.appendChild(paragraph(assetMeta(data.asset), "muted"));
      if (data.asset.description) {
        assetPanel.appendChild(paragraph(data.asset.description, "pre-wrap"));
      }
      assetPanel.appendChild(
        paragraph("Fair market value: " + formatUsd(data.asset.fair_market_value_usd_cents)),
      );
      auctionDetail.appendChild(assetPanel);
    }

    var bidsPanel = el("div", "panel");
    bidsPanel.appendChild(heading("Bids", 4));
    var bidsBody = el("div");
    bidsPanel.appendChild(bidsBody);
    var bidRows: string[][] = [];
    var bidItems = data.bids ? data.bids : [];
    var bidIndex: number;
    for (bidIndex = 0; bidIndex < bidItems.length; bidIndex += 1) {
      var bid = bidItems[bidIndex];
      if (!bid) {
        continue;
      }
      bidRows.push([
        formatDc(bid.amount),
        bid.bidder_username ? bid.bidder_username : "\u2014",
        formatUtc(bid.created_at),
        humanize(bid.status ? bid.status : ""),
      ]);
    }
    if (bidRows.length === 0) {
      bidsBody.appendChild(paragraph("No bids yet.", "muted"));
    } else {
      bidsBody.appendChild(
        wrapTable(tableEl(["Amount", "Bidder", "Created", "Status"], bidRows)),
      );
    }
    auctionDetail.appendChild(bidsPanel);

    if (auction.status === "OPEN") {
      auctionDetail.appendChild(buildBidForm(auction.id));
    }
    var current = getSession();
    var username = current && current.member ? current.member.username : "";
    var winner = readString(auction, "winner_username");
    var isWinner = !!winner && winner === username;
    var canResolveDispute =
      auction.status === "PENDING_RECEIPT" &&
      !!winner &&
      !isWinner &&
      hasAnyRole(["ADMIN", "DMC_MEMBER"]);
    var showAuctionActions =
      (auction.status === "OPEN" && canCloseAuctions) ||
      (auction.status === "PENDING_RECEIPT" && (isWinner || canResolveDispute));
    if (showAuctionActions) {
      auctionDetail.appendChild(buildAuctionActions(auction));
    }
  }

  function loadAuctionDetail(id: string): void {
    showLoading(auctionDetail, "Loading auction...");
    get<AuctionDetail>("/auctions/" + encodeURIComponent(id), function (error, data) {
      if (selectedAuctionId !== id) {
        return;
      }
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(auctionDetail, "Could not load this auction.");
        return;
      }
      if (!data) {
        showEmpty(auctionDetail, "Auction not found.");
        return;
      }
      renderAuctionDetail(data);
    });
  }

  function renderAuctionList(items: unknown[]): void {
    clearChildren(auctionBody);
    if (items.length === 0) {
      auctionBody.appendChild(paragraph("No auctions are available.", "muted"));
      clearChildren(auctionDetail);
      selectedAuctionId = "";
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var auction = items[index];
      var id = readString(auction, "id");
      if (!id) {
        continue;
      }
      var select = buttonEl("Select", "button");
      select.setAttribute("data-auction-id", id);
      select.setAttribute("aria-label", "Select auction " + auctionLabel(auction));
      select.addEventListener("click", function (event) {
        var target = event.currentTarget as HTMLButtonElement;
        var auctionId = target.getAttribute("data-auction-id");
        if (!auctionId) {
          return;
        }
        selectedAuctionId = auctionId;
        setNotice(auctionNotice, "", "error");
        loadAuctionDetail(auctionId);
      });
      rows.push([
        auctionLabel(auction),
        formatDc(readString(auction, "reserve_price")),
        formatDc(readString(auction, "min_increment")),
        formatUtc(readString(auction, "ends_at")),
        humanize(readString(auction, "status")),
        formatDc(readString(auction, "winning_bid")),
        select,
      ]);
    }
    auctionBody.appendChild(
      wrapTable(
        tableEl(
          ["Asset", "Reserve", "Minimum increment", "Ends", "Status", "Winning bid", "Action"],
          rows,
        ),
      ),
    );
  }

  function loadAuctions(): void {
    showLoading(auctionBody, "Loading auctions...");
    get<unknown>("/auctions", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(auctionBody, "Could not load auctions.");
        return;
      }
      var items = readItems(data);
      renderAuctionList(items);
      if (items.length === 0) {
        return;
      }
      var stillSelected = false;
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var id = readString(items[index], "id");
        if (id && id === selectedAuctionId) {
          stillSelected = true;
          break;
        }
      }
      var first = items[0];
      var firstId = readString(first, "id");
      if (!stillSelected && firstId) {
        selectedAuctionId = firstId;
        setNotice(auctionNotice, "", "error");
      }
      if (selectedAuctionId) {
        loadAuctionDetail(selectedAuctionId);
      }
    });
  }

  function refreshAuctions(): void {
    loadAuctions();
  }

  var lifecycleHost = el("div");
  container.appendChild(lifecycleHost);
  renderAssetLifecycle(lifecycleHost);
  loadAssets();
  if (auctionsEnabled) {
    loadAuctions();
  }
}

function renderAssetLifecycle(container: HTMLElement): void {
  if (!hasAnyRole(["ADMIN", "MARKET_ADMIN"])) {
    return;
  }
  var panel = el("div", "panel");
  panel.appendChild(heading("Asset lifecycle", 2));
  panel.appendChild(
    paragraph(
      "Record inspections, custody transfers, condition changes, damage, loss, depreciation, and physical reconciliation. Disposal needs an independent administrator.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var assetSelect = selectEl("asset_id", [{ value: "", label: "Loading assets..." }], false);
  var kind = selectEl(
    "kind",
    [
      { value: "INSPECTION", label: "Inspection" },
      { value: "CUSTODY_TRANSFER", label: "Custody transfer" },
      { value: "CONDITION_CHANGE", label: "Condition change" },
      { value: "DAMAGE", label: "Damage" },
      { value: "LOSS", label: "Loss" },
      { value: "RECONCILIATION", label: "Reconciliation" },
      { value: "DEPRECIATION", label: "Depreciation" },
    ],
    false,
  );
  var note = textAreaEl("note", 2);
  var evidence = textAreaEl("evidence", 2);
  var toCustodian = inputEl("to_custodian", "text");
  var toLocation = inputEl("to_location", "text");
  var toCondition = inputEl("to_condition", "text");
  var quantity = inputEl("quantity", "number", "1");
  var counted = inputEl("counted_quantity", "number", "0");
  var valueDelta = inputEl("value_delta_usd_cents", "number", "0");
  var eventForm = document.createElement("form");
  eventForm.setAttribute("novalidate", "novalidate");
  eventForm.appendChild(formField("Asset", assetSelect));
  eventForm.appendChild(formField("Event", kind));
  eventForm.appendChild(formField("Note", note));
  eventForm.appendChild(formField("Evidence note", evidence));
  eventForm.appendChild(formField("New custodian", toCustodian));
  eventForm.appendChild(formField("New location", toLocation));
  eventForm.appendChild(formField("New condition", toCondition));
  eventForm.appendChild(formField("Lost quantity", quantity));
  eventForm.appendChild(formField("Counted quantity", counted));
  eventForm.appendChild(formField("Value delta in USD cents", valueDelta));
  var record = buttonEl("Record event", "submit", "button-primary");
  eventForm.appendChild(record);
  panel.appendChild(notice);
  panel.appendChild(eventForm);
  var eventBody = el("div");
  panel.appendChild(eventBody);

  var disposalForm = document.createElement("form");
  disposalForm.setAttribute("novalidate", "novalidate");
  var disposalReason = textAreaEl("reason", 3);
  var proceeds = inputEl("expected_proceeds_usd_cents", "number", "0");
  disposalForm.appendChild(formField("Disposal reason", disposalReason));
  disposalForm.appendChild(formField("Expected proceeds in USD cents", proceeds));
  var propose = buttonEl("Propose disposal", "submit", "button-danger");
  disposalForm.appendChild(propose);
  panel.appendChild(disposalForm);
  var disposalBody = el("div");
  panel.appendChild(disposalBody);
  container.appendChild(panel);

  function loadAssetOptions(): void {
    get<AssetList>(withQuery("/assets", [["limit", 200]]), function (error, data) {
      if (error) {
        setNotice(notice, error.message, "error");
        return;
      }
      clearChildren(assetSelect);
      var items = data && data.items ? data.items : [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var asset = items[index];
        if (!asset) {
          continue;
        }
        var option = document.createElement("option");
        option.value = asset.id;
        option.textContent = asset.name + " (" + asset.status + ")";
        assetSelect.appendChild(option);
      }
      if (items[0] && !assetSelect.value) {
        assetSelect.value = items[0].id;
        loadEvents();
      }
    });
  }

  function loadEvents(): void {
    if (!assetSelect.value) {
      return;
    }
    showLoading(eventBody, "Loading events...");
    get<unknown>("/assets/" + encodeURIComponent(assetSelect.value) + "/events", function (error, data) {
      if (error) {
        showEmpty(eventBody, "Could not load asset events.");
        setNotice(notice, error.message, "error");
        return;
      }
      var items = readItems(data);
      clearChildren(eventBody);
      if (items.length === 0) {
        eventBody.appendChild(paragraph("No lifecycle events are recorded.", "muted"));
        return;
      }
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index] as Record<string, unknown>;
        rows.push([
          humanize(readString(item, "kind")),
          readString(item, "note"),
          readString(item, "to_custodian") || readString(item, "to_condition") || "",
          String(item["quantity_delta"] || 0),
          String(item["value_delta_usd_cents"] || 0),
          readString(item, "actor"),
          formatUtc(readString(item, "created_at")),
        ]);
      }
      eventBody.appendChild(
        wrapTable(
          tableEl(
            ["Event", "Note", "Result", "Quantity", "Value cents", "Actor", "When"],
            rows,
          ),
        ),
      );
    });
  }

  function loadDisposals(): void {
    showLoading(disposalBody, "Loading disposal proposals...");
    get<unknown>("/assets/disposals", function (error, data) {
      if (error) {
        showEmpty(disposalBody, "Could not load disposal proposals.");
        return;
      }
      var items = readItems(data);
      clearChildren(disposalBody);
      if (items.length === 0) {
        disposalBody.appendChild(paragraph("No disposal proposals are recorded.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index] as Record<string, unknown>;
        var actions = el("div");
        if (readString(item, "status") === "PROPOSED" && hasRole("ADMIN")) {
          var approve = decisionButton("Approve", readString(item, "id"), "APPROVED", loadDisposals);
          var reject = decisionButton("Reject", readString(item, "id"), "REJECTED", loadDisposals);
          actions.appendChild(approve);
          actions.appendChild(reject);
        }
        rows.push([
          readString(item, "asset_name"),
          humanize(readString(item, "status")),
          readString(item, "reason"),
          readString(item, "proposed_by"),
          formatUsd(item["expected_proceeds_usd_cents"] as Numeric),
          formatUtc(readString(item, "created_at")),
          actions,
        ]);
      }
      disposalBody.appendChild(
        wrapTable(
          tableEl(
            ["Asset", "Status", "Reason", "Proposed by", "Expected", "Created", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  function decisionButton(
    label: string,
    id: string,
    decision: string,
    reload: () => void,
  ): HTMLButtonElement {
    var button = buttonEl(label, "button", decision === "REJECTED" ? "button-danger" : "");
    button.addEventListener("click", function () {
      var note = window.prompt("Decision note (at least 10 characters):");
      if (!note || note.trim().length < 10) {
        return;
      }
      button.disabled = true;
      post<unknown>(
        "/assets/disposals/" + encodeURIComponent(id) + "/decide",
        { decision: decision, note: note.trim() },
        function (error) {
          button.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Disposal decision recorded.", "success");
          reload();
          loadAssetOptions();
        },
      );
    });
    return button;
  }

  assetSelect.addEventListener("change", loadEvents);

  eventForm.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!assetSelect.value) {
      setNotice(notice, "Select an asset.", "error");
      return;
    }
    var payload: Record<string, unknown> = {
      kind: kind.value,
      note: note.value.trim(),
      evidence: evidence.value.trim(),
      to_custodian: toCustodian.value.trim(),
      to_location: toLocation.value.trim(),
      to_condition: toCondition.value.trim(),
      quantity: parseInt(quantity.value, 10) || 0,
      counted_quantity: parseInt(counted.value, 10) || 0,
      value_delta_usd_cents: parseInt(valueDelta.value, 10) || 0,
    };
    record.disabled = true;
    post<unknown>(
      "/assets/" + encodeURIComponent(assetSelect.value) + "/events",
      payload,
      function (error) {
        record.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Lifecycle event recorded.", "success");
        loadEvents();
        loadAssetOptions();
      },
    );
  });

  disposalForm.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!assetSelect.value) {
      setNotice(notice, "Select an asset.", "error");
      return;
    }
    if (disposalReason.value.trim().length < 20) {
      setNotice(notice, "Enter a disposal reason of at least 20 characters.", "error");
      return;
    }
    propose.disabled = true;
    post<unknown>(
      "/assets/" + encodeURIComponent(assetSelect.value) + "/disposals",
      {
        reason: disposalReason.value.trim(),
        expected_proceeds_usd_cents: parseInt(proceeds.value, 10) || 0,
      },
      function (error) {
        propose.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Disposal proposed.", "success");
        disposalForm.reset();
        loadDisposals();
      },
    );
  });

  loadAssetOptions();
  loadDisposals();
}
