---
title: Build Lab
description: Play engineering scenarios solo, co-op, or duel, manage sessions, build decks, and (for administrators) author and publish scenarios.
section: Learn and collect
order: 160
---

# Build Lab

Build Lab is a turn-based engineering game. You spend action points in a deterministic scenario, investigate components, repair defects, verify fixes, and complete objectives. First completions can pay XP. Solo, cooperative, competitive, and sandbox sessions all use the same rules.

**Who this is for:** every signed-in member when the Build Lab feature is enabled. Administrators also see the **Author** tab. **Before you start:** sign in.

[[shot:build-lab-overview|Build Lab Scenarios tab with Deck selector and scenario table with Solo, Co-op, and Duel buttons|Choose a deck, pick a scenario, and choose Solo, Co-op, or Duel.]]

## Start and play a scenario

1. Open **Build Lab** from **Learn and collect**.
2. On the **Scenarios** tab, choose a **Deck** in the selector above the table (the starter deck is used if you do not choose one).
3. Find a scenario in the table (**Scenario**, **Mode**, **Difficulty**, **Reward**, **Start**) and press **Solo**, **Co-op**, or **Duel**.
4. In the session screen, review **Resources**, **Components**, **Objectives**, and **Discovered defects**. Co-op and duel sessions open a **Lobby** first; the host presses **Start session** after players join.
5. On your turn, choose a **Target** (a defect, **No target**, or a component), play one card from **Your hand** using its play button, then press **End turn**.
6. Watch the **Log** for the result of every action. When the session ends, **Result** shows the score and a **Show replay** button.

**What happens next:** patch and regression cards need a defect target; investigation cards can target a component. Some defects stay hidden until investigated. On completion the first-time XP reward is paid once. **Common errors:** "It is another player's turn. Waiting for them to act." on co-op/duel; a card that needs a defect cannot be played without a defect target.

[[shot:build-lab-session|Build Lab session with Resources, Components, Objectives, Discovered defects, Your hand, Target, and Log|A live session: pick a target, play a card from your hand, then end the turn.]]

[[video:build-lab-play|Start and play a Build Lab scenario]]

## Resume a session or join another player

1. Open the **My sessions** tab to see your sessions with **Title**, **Mode**, **Status**, **Turn**, and **Open**.
2. Press **Open** to resume or review a session. Completed sessions offer **Show replay**.
3. To join someone else's session, enter their **Session id** under **Join a session** and press **Join**.
4. Inside an active session, press **Abandon session** to end it (confirm first). Use **Back** to return to the list.

**Common errors:** "Session id" must be exact. Joining a full or completed session is rejected by the server.

## Build a deck

1. Open the **Deck builder** tab.
2. Enter a **Deck name** and choose the cards for the deck from the card library shown (the tab lists available cards and your saved decks).
3. Press **Save deck**.
4. Choose your saved deck in the **Deck** selector on the **Scenarios** tab before starting a session.

**Common errors:** a deck needs a name and a valid card selection; the server returns a message if the deck is empty or contains invalid cards.

[[shot:build-lab-deck|Build Lab Deck builder tab with Deck name, card library, and Save deck|Saved decks appear in the Deck selector on the Scenarios tab.]]

## Author scenarios (administrators)

Administrators see the **Author** tab. Definitions are validated with the same rules as the content loader. Saving creates a new version and unpublishes the scenario until you publish it. Preview starts a sandbox session and never pays XP.

1. Open the **Author** tab.
2. Press **Edit** on an existing scenario, or press **New scenario** to start a blank form.
3. Fill **Code** (lowercase slug, 3-80 characters; locked while editing), **Title**, **Mode** (Incident, Architecture, Algorithm, Research, Systems, Release, Cooperative, Competitive, Sandbox, Tutorial), **Difficulty** (Intro, Standard, Advanced, Expert), **Reward XP** (first completion only), and **Definition JSON**.
4. Press **Save draft** to validate and save a new version.
5. Press **Preview sandbox** to test the definition in a sandbox session.
6. When satisfied, press **Publish**.

**What happens next:** "Saved." creates a new version; preview opens a sandbox session; publishing makes the scenario available on the Scenarios tab. **Common errors:** "Definition JSON" must be valid JSON and satisfy the scenario schema; the server message names the problem. "Enter a valid code." for the slug.

[[shot:build-lab-author|Build Lab Author tab with scenario list and Code, Title, Mode, Difficulty, Reward XP, Definition JSON, Save draft, Publish, and Preview sandbox|Authoring validates definitions, saves versions, previews in sandbox, and publishes.]]

[[video:build-lab-author|Author, preview, and publish a Build Lab scenario]]

## Related tasks

- [Atlas](atlas.html) for campaign chapters that connect to Build Lab scenarios.
- [Wallet](wallet.html) for XP balances.
- [Glossary](glossary.html) for **Action points**, **Defect**, **Verification**, and **Sandbox**.
