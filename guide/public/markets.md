---
title: Markets
description: Browse club markets, read the order book and recent trades, place buy and sell limit orders, and cancel open orders.
section: Money
order: 60
---

# Markets

Markets is a limit-order marketplace for club-recognized items priced in DC. You place buy or sell orders at a price per unit; the server matches orders in price-time priority and records every trade. There is no cash market and no DC-to-USD pair.

**Who this is for:** every signed-in member when the exchange feature is enabled. DMC members also see **Treasury order** and **Allocate market units** forms. **Before you start:** sign in and have enough DC for buy orders (or units to sell).

[[shot:markets-overview|Markets page with Available markets table, market detail, Order book, Recent trades, Your position, Buy units, and Sell units|Select a market to see its order book, recent trades, your position, and order forms.]]

## Browse a market

1. Open **Markets** from **Money**.
2. In **Available markets**, the table lists **Market**, **Code**, **Category**, **Reference value**, **Status**, and a **View market** button. The first market opens automatically.
3. Press **View market** to switch markets.
4. Read the market header (code, category, reference value, status), then:
   - **Order book** — **Last price**, **VWAP**, **Bids** and **Asks** tables with **Price** and **Quantity** (top 20 levels). It auto-refreshes; the status line shows "Updated ...".
   - **Recent trades** — **Time**, **Price**, **Quantity**.
   - **Your position** — "Your holdings: N units." and **Your orders**.

## Place a buy or sell order

1. In **Buy units** (or **Sell units**), enter the **Price** in DC per unit, for example `12.50`.
2. Enter the **Quantity** as whole units.
3. Press **Place buy order** (or **Place sell order**).

**What happens next:** the notice says "Order placed." The order appears under **Your orders** with status **Open**, **Partial**, **Filled**, or **Cancelled**; the order book and your holdings refresh. A buy order may fill immediately if it crosses an ask. Unfilled quantities stay on the book until filled or cancelled.

[[shot:markets-order-form|Buy units and Sell units panels with Price, Quantity, and Place buy order / Place sell order buttons|Orders are limit orders: enter the DC price per unit and a whole quantity.]]

[[shot:markets-order-result|Markets page after placing an order showing the Order placed notice and the new row in Your orders|A placed order appears under Your orders with its remaining quantity and status.]]

[[video:markets-place-order|Place a buy or sell order on a market]]

**Common errors:**

- "Enter an amount in DC." / "Amount must be greater than zero." / "Enter DC with at most two decimal places, for example 125.50." — fix the price.
- "Enter a whole number." / "Enter a whole number greater than zero." — the quantity must be a positive whole number.
- Server errors such as insufficient DC or insufficient units appear in the red notice above the form.

## Cancel an open order

1. Under **Your orders**, find an order with status **Open** or **Partial**.
2. Press **Cancel order** and confirm in the dialog.
3. The remaining quantity is released and any reserved DC or units return to your balance.

**What happens next:** the notice says "Order cancelled." The order shows **Cancelled** and the order book refreshes. Filled quantity cannot be cancelled. **Common error:** "Cancel this order?" confirmation was dismissed, so nothing changed.

[[shot:markets-cancel-order|Your orders table with Cancel order button and the order cancelled notice|Only Open or Partial orders show Cancel order.]]

[[video:markets-cancel-order|Cancel an open market order]]

## DMC member tools

Members with the **DMC_MEMBER** role see two extra panels below the order forms:

- **Treasury order** — enter **Price** and **Quantity** and press **Submit treasury order** to add liquidity to the market. The notice says "Treasury order submitted."
- **Allocate market units** — enter **Member username** and **Quantity** and press **Allocate units** to allocate treasury-held units to a member. The notice says "Allocated N units to username."

[[shot:markets-treasury-order|Treasury order and Allocate market units panels visible to DMC members|DMC members can add treasury liquidity and allocate units to a member.]]

**Common errors:** "Enter a member username."; "Enter a whole number greater than zero." for quantity.

## Related tasks

- [Treasury](treasury.html) for the club shop and procurement.
- [Assets](assets.html) for asset auctions.
- [Wallet](wallet.html) for DC balances.
- [Glossary](glossary.html) for **VWAP**, **Bid**, **Ask**, **Limit order**, and **Partial fill**.
