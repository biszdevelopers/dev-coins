import { apiLogin, ensureVerifiedMfa } from "../harness.mjs";

async function openMarket(ctx) {
  await ctx.page.locator("#app-view").getByRole("button", { name: /View market/ }).first().waitFor();
  await ctx.page.locator("#app-view").getByRole("button", { name: /View market/ }).first().click();
  await ctx.page.getByRole("heading", { name: "Buy units" }).waitFor();
  await ctx.settle();
}

function panelByHeading(ctx, heading) {
  return ctx.page.locator("#app-view .panel").filter({
    has: ctx.page.getByRole("heading", { name: heading, exact: true }),
  }).first();
}

export const moneyScenarios = [
  {
    slug: "markets-place-order",
    group: "public",
    title: "Buy market units with a limit order",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#markets");
      await ctx.page.getByRole("heading", { name: "Markets", exact: true }).waitFor();
      await ctx.title("Buy market units", "Place a limit buy order and see it fill against the order book.", [
        "A buy order holds price x quantity in DC until it fills or is cancelled.",
        "The seeded market has a treasury ask at 9.00 DC.",
      ]);
      await ctx.step("1", "Open the USB-C cable market.");
      await openMarket(ctx);
      await ctx.capture("markets-overview");
      await ctx.step("2", "In Buy units, enter 9.00 DC per unit and quantity 2.");
      const buy = panelByHeading(ctx, "Buy units");
      await buy.getByLabel("Price").fill("9.00");
      await buy.getByLabel("Quantity").fill("2");
      await ctx.focus("#app-view");
      await ctx.wait(1000);
      await ctx.capture("markets-order-form");
      await ctx.step("3", "Select Place buy order.");
      await buy.getByRole("button", { name: "Place buy order" }).click();
      await buy.getByText("Order placed.").waitFor();
      await ctx.settle();
      await ctx.focus(".alert-success");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.capture("markets-order-result");
      await ctx.step("4", "Your position and the order book now show the result.");
      await ctx.focus("#app-view .panel:has-text('Your position')");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Buy order filled", [
        "Alice bought 2 units at 9.00 DC each (18.00 DC total).",
        "Her holdings increased by 2 units.",
        "The order and trade appear in the market panels.",
      ]);
    },
  },
  {
    slug: "markets-cancel-order",
    group: "public",
    title: "Cancel an open market order",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#markets");
      await ctx.page.getByRole("heading", { name: "Markets", exact: true }).waitFor();
      await ctx.title("Cancel an open order", "Place a resting order, then cancel it and get the held DC back.", [
        "A buy order far below the market price rests in the book until cancelled.",
      ]);
      await ctx.step("1", "Open the market and place a resting buy order at 1.00 DC for 1 unit.");
      await openMarket(ctx);
      const buy = panelByHeading(ctx, "Buy units");
      await buy.getByLabel("Price").fill("1.00");
      await buy.getByLabel("Quantity").fill("1");
      await buy.getByRole("button", { name: "Place buy order" }).click();
      await buy.getByText("Order placed.").waitFor();
      await ctx.settle();
      await ctx.step("2", "In Your orders, select Cancel order.");
      const account = panelByHeading(ctx, "Your position");
      await account.getByRole("button", { name: /Cancel order/ }).first().waitFor();
      await ctx.focus("#app-view .table-actions");
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("markets-cancel-open-order");
      await account.getByRole("button", { name: /Cancel order/ }).first().click();
      await ctx.page.getByRole("dialog").waitFor();
      await ctx.wait(1200);
      await ctx.step("3", "Review the confirmation and choose Cancel order.");
      await ctx.page.getByRole("dialog").getByRole("button", { name: "Cancel order" }).click();
      await ctx.page.getByText("Order cancelled.").waitFor();
      await ctx.settle();
      await ctx.wait(1000);
      await ctx.capture("markets-order-cancelled");
      await ctx.end("Order cancelled", [
        "The open order was removed.",
        "The DC held for the order returned to Alice's wallet.",
      ]);
    },
  },
  {
    slug: "treasury-shop-order",
    group: "public",
    title: "Order an item from the club shop",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const inventory = await admin.get("/assets?limit=20");
      const asset = (inventory.payload.items || [])[0];
      if (!asset) throw new Error("no seeded asset for shop item");
      await admin.post("/shop/items", {
        asset_id: asset.id,
        title: "Guide demo keyboard",
        description: "Club-owned mechanical keyboard used for the guide demo.",
        condition: "USED_GOOD",
        price_minor: 1500,
        quantity: 1,
      });
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title("Order from the club shop", "Reserve a club item with DC and track the order.", [
        "DC is taken when the order is placed and stock is reserved.",
      ]);
      await ctx.step("1", "Choose the item and quantity in the Club shop.");
      const shop = panelByHeading(ctx, "Club shop");
      await shop.getByLabel("Item").selectOption({ label: "Guide demo keyboard (15.00 DC)" });
      await shop.getByLabel("Quantity").fill("1");
      await ctx.wait(1000);
      await ctx.capture("treasury-shop");
      await ctx.step("2", "Select Place order.");
      await shop.getByRole("button", { name: "Place order" }).click();
      await shop.getByText("Order reserved and DC transferred.").waitFor();
      await ctx.settle();
      await ctx.focus(".alert-success");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("treasury-shop-order-result");
      await ctx.step("3", "Open My orders to see the new order and its actions.");
      await ctx.openTab("My orders");
      await ctx.page.getByRole("heading", { name: "Shop orders" }).waitFor();
      await ctx.page.waitForTimeout(900);
      await ctx.capture("treasury-shop-orders");
      await ctx.wait(900);
      await ctx.end("Shop order placed", [
        "15.00 DC was reserved for the order.",
        "The order appears under My orders with Confirm delivery and Cancel actions.",
      ]);
    },
  },
  {
    slug: "services-offer",
    group: "public",
    title: "Publish a service listing",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#services");
      await ctx.page.getByRole("heading", { name: "Service marketplace" }).waitFor();
      await ctx.settle();
      await ctx.title("Offer a service", "Describe the work, deliverable, price, and completion conditions.", [
        "Buyers pay into escrow until they confirm the work is complete.",
      ]);
      await ctx.step("1", "Fill in the service details and price.");
      await ctx.page.getByLabel("Title").fill("Review a small patch");
      await ctx.page.getByLabel("Scope").fill("Review one small code patch and explain any problems clearly.");
      await ctx.page.getByLabel("Deliverable").fill("A short written review with concrete suggestions.");
      await ctx.page.getByLabel("Completion conditions").fill("The buyer confirms the review covers the patch and questions.");
      await ctx.page.getByLabel("Price in DC").fill("50");
      await ctx.page.getByLabel("Policy attestation").check();
      await ctx.page.getByLabel("Policy attestation").scrollIntoViewIfNeeded();
      await ctx.wait(1000);
      await ctx.capture("services-offer-form");
      await ctx.step("2", "Select Publish service.");
      await ctx.page.getByRole("button", { name: "Publish service" }).click();
      await ctx.page.getByText(/Service listing published|published/i).first().waitFor({ timeout: 5000 }).catch(() => null);
      await ctx.settle();
      await ctx.page.locator("#app-view table").filter({ hasText: "Review a small patch" }).waitFor();
      await ctx.focus("#app-view table");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.capture("services-listing-result");
      await ctx.poster();
      await ctx.end("Service published", [
        "The listing is OPEN and costs 50.00 DC.",
        "Other members can now order it; payment will be held in escrow.",
      ]);
    },
  },
  {
    slug: "services-order",
    group: "public",
    title: "Order a service with escrow",
    async run(ctx) {
      const alice = await apiLogin(ctx.baseURL, "alice");
      await alice.post("/services/listings", {
        title: "Review a small patch",
        scope: "Review one small code patch and explain any problems clearly.",
        deliverable: "A short written review with concrete suggestions.",
        completion_conditions: "The buyer confirms the review covers the patch and questions.",
        price_minor: 5000,
        policy_attested: true,
      });
      await ctx.loginQuietly("bob");
      await ctx.goto("/index.html#services");
      await ctx.page.getByRole("heading", { name: "Service marketplace" }).waitFor();
      await ctx.settle();
      await ctx.title("Order a service", "Reserve DC in escrow until you confirm the work is complete.", [
        "Bob orders Alice's patch review for 50.00 DC.",
      ]);
      await ctx.step("1", "Find the listing and select Order.");
      const listingPanel = panelByHeading(ctx, "Listings");
      await listingPanel.getByRole("button", { name: "Order" }).first().waitFor();
      await listingPanel.getByRole("button", { name: "Order" }).first().click();
      await ctx.page.getByRole("dialog").waitFor();
      await ctx.wait(1100);
      await ctx.step("2", "Review the escrow explanation and choose Order service.");
      await ctx.capture("services-order-confirm");
      await ctx.page.getByRole("dialog").getByRole("button", { name: "Order service" }).click();
      await ctx.page.getByText("Order placed and DC held in escrow.").waitFor();
      await ctx.settle();
      await ctx.wait(900);
      await ctx.step("3", "The order appears under Orders with the provider able to mark delivery.");
      await ctx.focus("#app-view .panel:has-text('Orders')");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.capture("services-order-result");
      await ctx.poster();
      await ctx.end("Service ordered", [
        "50.00 DC was moved from Bob's wallet into escrow.",
        "Alice can mark the work delivered; Bob can then confirm completion.",
      ]);
    },
  },
  {
    slug: "printing-order",
    group: "public",
    title: "Order a printed card edition",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const cards = await admin.get("/archive/cards?limit=200");
      const card = (cards.payload.items || []).find((item) => item.code === "atl-composition") || (cards.payload.items || [])[0];
      if (!card) throw new Error("no card available for print edition");
      const edition = await admin.post("/print/editions", {
        card_definition_id: card.id,
        code: "guide-demo-print",
        name: "Guide demo print",
        price_minor: 1000,
        quantity_limit: 2,
        design: { trimmed_mm: "63x88", bleed_mm: 3, orientation: "PORTRAIT", raster_dpi: 300 },
      });
      const editionId = edition.payload.id || (edition.payload.edition && edition.payload.edition.id);
      await admin.post(`/print/editions/${editionId}/status`, {
        status: "ACTIVE",
        authorization_reference: "GUIDE-DEMO",
      });
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#printing");
      await ctx.page.getByRole("heading", { name: "Printing", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title("Order a print", "Choose an active edition, enter delivery details, and pay in DC.", [
        "Delivery addresses are handled as private evidence.",
      ]);
      await ctx.step("1", "Select the edition and enter a delivery address.");
      const editionSelect = ctx.page.locator('#app-view select[name="edition_id"]');
      await editionSelect.selectOption({ label: "Guide demo print" });
      await ctx.page.locator('#app-view textarea[name="delivery_address"]').fill("Club room, front shelf, example club");
      await ctx.wait(900);
      await ctx.capture("printing-order-form");
      await ctx.step("2", "Select Submit print order.");
      await ctx.page.getByRole("button", { name: "Submit print order" }).click();
      await ctx.page.getByText("Print order submitted and paid in DC.").waitFor();
      await ctx.settle();
      await ctx.focus(".alert-success");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.step("3", "Open My print orders to track progress.");
      await ctx.openTab("My print orders");
      await ctx.page.getByRole("heading", { name: "Print orders" }).waitFor();
      await ctx.page.waitForTimeout(900);
      await ctx.capture("printing-orders");
      await ctx.page.getByRole("button", { name: "All", exact: true }).count().catch(() => 0);
      await ctx.poster();
      await ctx.end("Print order submitted", [
        "10.00 DC was charged for the edition.",
        "The order is listed with status Submitted and can be cancelled before approval.",
      ]);
    },
  },
];
