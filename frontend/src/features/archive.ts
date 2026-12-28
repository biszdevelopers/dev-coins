import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import type { ApiError } from "../core/api-client";
import { featureEnabled, getSession, hasAnyRole } from "../core/application";
import { promptForText } from "../core/dialogs";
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
  showError,
  showLoading,
} from "../core/dom";
import { countLabel, formatInteger, humanize, toNumber } from "../core/format";
import { isRecord, readString } from "../core/json";
import { termInfo } from "../core/labels";
import { parsePositiveInteger } from "../core/validation";

const SVG_NS = "http://www.w3.org/2000/svg";

interface CardView {
  id: string;
  code: string;
  name: string;
  rarity: string;
  series: string;
  category: string;
  flavor_text: string;
  knowledge_entry: string;
  art_style: string;
  accent_color: string;
  featured: boolean;
  pool_eligible: boolean;
  tradable: boolean;
  purchasable: boolean;
  achievement_only: boolean;
  creator_edition: boolean;
  direct_price_xp: number;
  fragment_yield: number;
  craft_fragments: number;
  craft_xp: number;
  collection_code: string;
  collection_name: string;
  owned_count: number;
  wishlisted: boolean;
  instance_id?: string | undefined;
  treatment?: string | undefined;
  inscription?: string | undefined;
  acquired_via?: string | undefined;
  locked?: boolean | undefined;
  acquired_at?: string | undefined;
}

interface CollectionView {
  code: string;
  name: string;
  description: string;
  owned: number;
  total: number;
  percent: number;
}

interface Counters {
  rare_misses: number;
  epic_misses: number;
  legendary_misses: number;
  ordinary_pulls: number;
  pending_featured_common?: boolean;
  pending_featured_uncommon?: boolean;
  pending_featured_rare?: boolean;
  pending_featured_epic?: boolean;
  pending_featured_legendary?: boolean;
}

interface XpView {
  earned: number;
  deterministic: number;
  spendable: number;
  pull_eligible: number;
  verified: number;
  level: number;
  vouchers: number;
  fragments: number;
  ordinary_pulls: number;
  xp_per_dc: number;
}

interface Overview {
  xp: XpView;
  collections: CollectionView[];
  counters: Counters;
  recent: CardView[];
  achievements: number;
  scratch_available: number;
}

interface PullOutcome extends CardView {
  ordinal: number;
  featured: boolean;
  guarantee: string;
}

interface PullResult {
  pull_id: string;
  batch_size: number;
  xp_cost: number;
  outcomes: PullOutcome[];
  counters: Counters;
  xp: XpView;
  vouchers_available: number;
}

interface ScratchItem {
  id: string;
  week_start: string;
  status: string;
  outcome_type: string | null;
  outcome_xp: number;
  outcome_fragments: number;
  outcome_treatment: string;
  revealed_at: string | null;
}

interface AchievementItem {
  code: string;
  name: string;
  description: string;
  category: string;
  awarded: boolean;
  card_name: string | null;
  card_rarity: string | null;
}

function asNumber(value: unknown): number {
  return typeof value === "number" || typeof value === "string"
    ? toNumber(value)
    : 0;
}

function asBool(value: unknown): boolean {
  return value === true;
}

function text(raw: Record<string, unknown>, key: string): string {
  return readString(raw, key);
}

function parseCard(raw: unknown): CardView | null {
  if (!isRecord(raw)) {
    return null;
  }
  return {
    id: text(raw, "id"),
    code: text(raw, "code"),
    name: text(raw, "name"),
    rarity: text(raw, "rarity"),
    series: text(raw, "series"),
    category: text(raw, "category"),
    flavor_text: text(raw, "flavor_text"),
    knowledge_entry: text(raw, "knowledge_entry"),
    art_style: text(raw, "art_style"),
    accent_color: text(raw, "accent_color") || "#3255A4",
    featured: asBool(raw["featured"]),
    pool_eligible: asBool(raw["pool_eligible"]),
    tradable: asBool(raw["tradable"]),
    purchasable: asBool(raw["purchasable"]),
    achievement_only: asBool(raw["achievement_only"]),
    creator_edition: asBool(raw["creator_edition"]),
    direct_price_xp: asNumber(raw["direct_price_xp"]),
    fragment_yield: asNumber(raw["fragment_yield"]),
    craft_fragments: asNumber(raw["craft_fragments"]),
    craft_xp: asNumber(raw["craft_xp"]),
    collection_code: text(raw, "collection_code"),
    collection_name: text(raw, "collection_name"),
    owned_count: asNumber(raw["owned_count"]),
    wishlisted: asBool(raw["wishlisted"]),
    instance_id:
      typeof raw["instance_id"] === "string"
        ? (raw["instance_id"] as string)
        : undefined,
    treatment:
      typeof raw["treatment"] === "string"
        ? (raw["treatment"] as string)
        : undefined,
    inscription:
      typeof raw["inscription"] === "string"
        ? (raw["inscription"] as string)
        : undefined,
    acquired_via:
      typeof raw["acquired_via"] === "string"
        ? (raw["acquired_via"] as string)
        : undefined,
    locked: raw["locked"] === true,
    acquired_at:
      typeof raw["acquired_at"] === "string"
        ? (raw["acquired_at"] as string)
        : undefined,
  };
}

function parseCards(data: unknown): CardView[] {
  var items: CardView[] = [];
  if (!isRecord(data) || !Array.isArray(data["items"])) {
    return items;
  }
  var source = data["items"] as unknown[];
  var index: number;
  for (index = 0; index < source.length; index += 1) {
    var card = parseCard(source[index]);
    if (card) {
      items.push(card);
    }
  }
  return items;
}

function parseXp(raw: unknown): XpView {
  if (!isRecord(raw)) {
    return {
      earned: 0,
      deterministic: 0,
      spendable: 0,
      pull_eligible: 0,
      verified: 0,
      level: 1,
      vouchers: 0,
      fragments: 0,
      ordinary_pulls: 0,
      xp_per_dc: 0,
    };
  }
  return {
    earned: asNumber(raw["earned"]),
    deterministic: asNumber(raw["deterministic"]),
    spendable: asNumber(raw["spendable"]),
    pull_eligible: asNumber(raw["pull_eligible"]),
    verified: asNumber(raw["verified"]),
    level: asNumber(raw["level"]),
    vouchers: asNumber(raw["vouchers"]),
    fragments: asNumber(raw["fragments"]),
    ordinary_pulls: asNumber(raw["ordinary_pulls"]),
    xp_per_dc: asNumber(raw["xp_per_dc"]),
  };
}

function parseCounters(raw: unknown): Counters {
  if (!isRecord(raw)) {
    return {
      rare_misses: 0,
      epic_misses: 0,
      legendary_misses: 0,
      ordinary_pulls: 0,
    };
  }
  return {
    rare_misses: asNumber(raw["rare_misses"]),
    epic_misses: asNumber(raw["epic_misses"]),
    legendary_misses: asNumber(raw["legendary_misses"]),
    ordinary_pulls: asNumber(raw["ordinary_pulls"]),
    pending_featured_common: asBool(raw["pending_featured_common"]),
    pending_featured_uncommon: asBool(raw["pending_featured_uncommon"]),
    pending_featured_rare: asBool(raw["pending_featured_rare"]),
    pending_featured_epic: asBool(raw["pending_featured_epic"]),
    pending_featured_legendary: asBool(raw["pending_featured_legendary"]),
  };
}

function parseCollections(data: unknown): CollectionView[] {
  var result: CollectionView[] = [];
  if (!isRecord(data)) {
    return result;
  }
  var source: unknown[] = Array.isArray(data["collections"])
    ? (data["collections"] as unknown[])
    : Array.isArray(data["items"])
      ? (data["items"] as unknown[])
      : [];
  var index: number;
  for (index = 0; index < source.length; index += 1) {
    var raw = source[index];
    if (!isRecord(raw)) {
      continue;
    }
    result.push({
      code: text(raw, "code"),
      name: text(raw, "name"),
      description: text(raw, "description"),
      owned: asNumber(raw["owned"]),
      total: asNumber(raw["total"]),
      percent: asNumber(raw["percent"]),
    });
  }
  return result;
}

function parseOverview(data: unknown): Overview | null {
  if (!isRecord(data)) {
    return null;
  }
  return {
    xp: parseXp(data["xp"]),
    collections: parseCollections(data),
    counters: parseCounters(data["counters"]),
    recent: parseCards({ items: data["recent"] }),
    achievements: asNumber(data["achievements"]),
    scratch_available: asNumber(data["scratch_available"]),
  };
}

function hashText(value: string): number {
  var hash = 2166136261;
  var index: number;
  for (index = 0; index < value.length; index += 1) {
    hash ^= value.charCodeAt(index);
    hash = (hash * 16777619) >>> 0;
  }
  return hash >>> 0;
}

function svgEl(name: string, attributes: { [key: string]: string }): SVGElement {
  var node = document.createElementNS(SVG_NS, name);
  var keys = Object.keys(attributes);
  var index: number;
  for (index = 0; index < keys.length; index += 1) {
    var key = keys[index];
    if (!key) {
      continue;
    }
    var value = attributes[key];
    if (typeof value === "string") {
      node.setAttribute(key, value);
    }
  }
  return node;
}

function cardArt(card: CardView): Element {
  var seed = hashText(card.code || card.name);
  var svg = svgEl("svg", {
    viewBox: "0 0 240 150",
    role: "img",
    "aria-label": "Abstract artwork for " + card.name,
    preserveAspectRatio: "xMidYMid slice",
  });
  svg.setAttribute("class", "card-art-svg");
  svg.appendChild(
    svgEl("rect", {
      x: "0",
      y: "0",
      width: "240",
      height: "150",
      fill: card.accent_color,
      opacity: "0.18",
    }),
  );
  var style = (card.art_style || "orbit").toLowerCase();
  var index: number;
  if (style === "grid") {
    for (index = 1; index < 6; index += 1) {
      svg.appendChild(
        svgEl("line", {
          x1: String(index * 40),
          y1: "0",
          x2: String(index * 40),
          y2: "150",
          stroke: card.accent_color,
          "stroke-width": "1",
          opacity: "0.55",
        }),
      );
    }
    for (index = 1; index < 4; index += 1) {
      svg.appendChild(
        svgEl("line", {
          x1: "0",
          y1: String(index * 37),
          x2: "240",
          y2: String(index * 37),
          stroke: card.accent_color,
          "stroke-width": "1",
          opacity: "0.55",
        }),
      );
    }
    svg.appendChild(
      svgEl("rect", {
        x: String(30 + (seed % 120)),
        y: String(20 + ((seed >> 3) % 80)),
        width: "46",
        height: "46",
        fill: card.accent_color,
        opacity: "0.85",
      }),
    );
  } else if (style === "signal" || style === "wave") {
    var points: string[] = [];
    for (index = 0; index <= 8; index += 1) {
      var y = 75 + Math.sin((seed % 17) + index * 1.3) * 42;
      points.push(index * 30 + "," + y.toFixed(1));
    }
    svg.appendChild(
      svgEl("polyline", {
        points: points.join(" "),
        fill: "none",
        stroke: card.accent_color,
        "stroke-width": "5",
        "stroke-linejoin": "round",
      }),
    );
  } else if (style === "stratify") {
    for (index = 0; index < 7; index += 1) {
      var width = 70 + ((seed >> index) % 150);
      svg.appendChild(
        svgEl("rect", {
          x: "20",
          y: String(15 + index * 18),
          width: String(width),
          height: "8",
          fill: card.accent_color,
          opacity: String(0.35 + index * 0.08),
        }),
      );
    }
  } else if (style === "constellation") {
    var dots: Array<[number, number]> = [];
    for (index = 0; index < 9; index += 1) {
      var px = 20 + ((seed >> (index * 2)) % 200);
      var py = 15 + ((seed >> (index * 3)) % 120);
      dots.push([px, py]);
    }
    for (index = 1; index < dots.length; index += 1) {
      var previous = dots[index - 1]!;
      var current = dots[index]!;
      svg.appendChild(
        svgEl("line", {
          x1: String(previous[0]),
          y1: String(previous[1]),
          x2: String(current[0]),
          y2: String(current[1]),
          stroke: card.accent_color,
          "stroke-width": "1",
          opacity: "0.45",
        }),
      );
    }
    for (index = 0; index < dots.length; index += 1) {
      var dot = dots[index]!;
      svg.appendChild(
        svgEl("circle", {
          cx: String(dot[0]),
          cy: String(dot[1]),
          r: String(2 + (index % 3)),
          fill: card.accent_color,
        }),
      );
    }
  } else if (style === "blueprint") {
    for (index = 0; index < 4; index += 1) {
      svg.appendChild(
        svgEl("rect", {
          x: String(18 + index * 14),
          y: String(14 + index * 10),
          width: String(204 - index * 28),
          height: String(122 - index * 20),
          fill: "none",
          stroke: card.accent_color,
          "stroke-width": "2",
          opacity: "0.6",
        }),
      );
    }
    svg.appendChild(
      svgEl("line", {
        x1: "18",
        y1: "136",
        x2: "222",
        y2: "14",
        stroke: card.accent_color,
        "stroke-width": "2",
        opacity: "0.7",
      }),
    );
  } else if (style === "bloom") {
    for (index = 0; index < 8; index += 1) {
      var angle = (index / 8) * Math.PI * 2;
      svg.appendChild(
        svgEl("circle", {
          cx: String(120 + Math.cos(angle) * 42),
          cy: String(75 + Math.sin(angle) * 42),
          r: "26",
          fill: card.accent_color,
          opacity: "0.35",
        }),
      );
    }
    svg.appendChild(
      svgEl("circle", {
        cx: "120",
        cy: "75",
        r: "22",
        fill: card.accent_color,
        opacity: "0.9",
      }),
    );
  } else if (style === "prism") {
    svg.appendChild(
      svgEl("polygon", {
        points: "20,130 110,20 140,130",
        fill: card.accent_color,
        opacity: "0.75",
      }),
    );
    svg.appendChild(
      svgEl("polygon", {
        points: "120,130 180,45 222,130",
        fill: card.accent_color,
        opacity: "0.4",
      }),
    );
  } else {
    svg.appendChild(
      svgEl("circle", {
        cx: "120",
        cy: "75",
        r: "62",
        fill: "none",
        stroke: card.accent_color,
        "stroke-width": "3",
      }),
    );
    svg.appendChild(
      svgEl("ellipse", {
        cx: "120",
        cy: "75",
        rx: "90",
        ry: "30",
        fill: "none",
        stroke: card.accent_color,
        "stroke-width": "2",
        opacity: "0.65",
        transform: "rotate(-22 120 75)",
      }),
    );
    svg.appendChild(
      svgEl("circle", {
        cx: String(60 + (seed % 120)),
        cy: String(30 + ((seed >> 4) % 90)),
        r: "9",
        fill: card.accent_color,
      }),
    );
  }
  return svg;
}

function rarityClass(rarity: string): string {
  return "rarity-" + (rarity || "common").toLowerCase();
}

function cardTile(card: CardView, onOpen?: () => void): HTMLElement {
  var tile = el(
    "article",
    "archive-card " + rarityClass(card.rarity) +
      (card.featured ? " featured" : ""),
  );
  var art = el("div", "card-art");
  art.appendChild(cardArt(card));
  var badges = el("div", "card-badges");
  var rarity = el("span", "card-rarity");
  rarity.textContent = humanize(card.rarity);
  badges.appendChild(rarity);
  if (card.featured) {
    var featured = el("span", "card-featured");
    featured.textContent = "Featured";
    badges.appendChild(featured);
  }
  if (card.treatment && card.treatment !== "STANDARD") {
    var treatment = el("span", "card-treatment");
    treatment.textContent = humanize(card.treatment);
    badges.appendChild(treatment);
  }
  art.appendChild(badges);
  tile.appendChild(art);
  var body = el("div", "card-body");
  var name = el("h3", "card-name");
  name.textContent = card.name;
  body.appendChild(name);
  var meta = el("p", "card-meta");
  meta.textContent =
    card.collection_name + (card.series ? " - " + card.series : "");
  body.appendChild(meta);
  if (typeof card.owned_count !== "undefined" && card.owned_count > 0) {
    var owned = el("p", "card-owned");
    owned.textContent = "Owned: " + card.owned_count;
    body.appendChild(owned);
  }
  if (onOpen) {
    var open = buttonEl("Inspect", "button");
    open.className = "small card-open";
    open.addEventListener("click", onOpen);
    body.appendChild(open);
  }
  tile.appendChild(body);
  return tile;
}

function cardGrid(cards: CardView[], onOpen: (card: CardView) => void): HTMLElement {
  var grid = el("div", "card-grid");
  var index: number;
  for (index = 0; index < cards.length; index += 1) {
    var card = cards[index];
    if (!card) {
      continue;
    }
    (function (current: CardView) {
      grid.appendChild(
        cardTile(current, function () {
          onOpen(current);
        }),
      );
    })(card);
  }
  return grid;
}

function detailPanel(card: CardView): HTMLElement {
  var panel = el("div", "panel card-detail");
  var header = el("div", "card-detail-head");
  header.appendChild(heading(card.name, 2));
  var close = buttonEl("Close", "button");
  close.className = "small";
  header.appendChild(close);
  panel.appendChild(header);
  panel.appendChild(
    paragraph(
      humanize(card.rarity) + " - " + card.collection_name +
        (card.category ? " - " + card.category : ""),
      "muted small",
    ),
  );
  if (card.flavor_text) {
    panel.appendChild(paragraph(card.flavor_text, "card-flavor"));
  }
  if (card.knowledge_entry) {
    panel.appendChild(heading("Knowledge entry", 3));
    panel.appendChild(paragraph(card.knowledge_entry, "card-knowledge"));
  }
  if (card.achievement_only) {
    panel.appendChild(
      paragraph(
        "This is an account-bound achievement card. It cannot be purchased or traded.",
        "muted small",
      ),
    );
  } else {
    panel.appendChild(
      paragraph(
        "Direct price: " + formatInteger(card.direct_price_xp) + " XP. " +
          "Dismantles into " +
          countLabel(card.fragment_yield, "fragment", "fragments") + ". " +
          "Crafting costs " +
          countLabel(card.craft_fragments, "fragment", "fragments") + " and " +
          formatInteger(card.craft_xp) + " XP.",
        "muted small",
      ),
    );
  }
  close.addEventListener("click", function () {
    panel.parentNode?.removeChild(panel);
  });
  return panel;
}

export function renderArchive(container: HTMLElement): void {
  container.appendChild(heading("Archive", 1));
  container.appendChild(
    paragraph(
      "Collect cards, complete collections, craft cards from fragments, and trade with other members. Pulls cost earned XP, and the odds and guarantees are explained below. Every card you own is kept in your binder.",
      "muted",
    ),
  );
  var feedback = alertBox();
  container.appendChild(feedback);
  var summary = el("div", "archive-summary");
  container.appendChild(summary);
  var tabsEl = el("div", "tab-bar");
  tabsEl.setAttribute("role", "tablist");
  container.appendChild(tabsEl);
  var body = el("div", "archive-body");
  container.appendChild(body);

  var state: {
    overview: Overview | null;
    binder: CardView[];
    catalog: CardView[];
    vouchers: Array<{ id: string; redeemed_at: string | null }>;
  } = { overview: null, binder: [], catalog: [], vouchers: [] };

  var tabs: Array<{ id: string; label: string; render: () => void }> = [];
  var active = "pull";

  function renderSummary(): void {
    clearChildren(summary);
    if (!state.overview) {
      showLoading(summary, "Loading Archive...");
      return;
    }
    var xp = state.overview.xp;
    var top = el("div", "archive-stats");
    var stats: Array<[string, string]> = [
      ["Earned XP", formatInteger(xp.earned)],
      ["Pulls available", formatInteger(Math.floor(xp.earned / 100))],
      ["Verified level", formatInteger(xp.level)],
      ["Fragments", formatInteger(xp.fragments)],
      ["Vouchers", formatInteger(xp.vouchers)],
      ["Achievements", formatInteger(state.overview.achievements)],
    ];
    var index: number;
    for (index = 0; index < stats.length; index += 1) {
      var pair = stats[index];
      if (!pair) {
        continue;
      }
      var stat = el("div", "archive-stat");
      var label = el("span", "archive-stat-label");
      label.textContent = pair[0];
      var value = el("strong", "archive-stat-value");
      value.textContent = pair[1];
      stat.appendChild(label);
      stat.appendChild(value);
      top.appendChild(stat);
    }
    summary.appendChild(top);
    summary.appendChild(
      paragraph(
        "Collection progress shows how many cards from each collection are in your binder.",
        "muted small",
      ),
    );
    var progress = el("div", "collection-progress");
    for (index = 0; index < state.overview.collections.length; index += 1) {
      var collection = state.overview.collections[index];
      if (!collection) {
        continue;
      }
      var row = el("div", "collection-row");
      var name = el("span", "collection-name");
      name.textContent = collection.name;
      var bar = el("div", "progress-track");
      bar.setAttribute("role", "progressbar");
      bar.setAttribute("aria-label", collection.name + " collection progress");
      bar.setAttribute("aria-valuemin", "0");
      bar.setAttribute("aria-valuemax", "100");
      bar.setAttribute("aria-valuenow", String(collection.percent));
      bar.setAttribute(
        "aria-valuetext",
        collection.owned + " of " + collection.total + " cards",
      );
      var fill = el("div", "progress-fill");
      fill.style.width = Math.max(0, Math.min(100, collection.percent)) + "%";
      bar.appendChild(fill);
      var count = el("span", "collection-count");
      count.textContent = collection.owned + "/" + collection.total;
      row.appendChild(name);
      row.appendChild(bar);
      row.appendChild(count);
      progress.appendChild(row);
    }
    summary.appendChild(progress);
  }

  function loadOverview(callback?: () => void): void {
    get<unknown>("/archive/overview", function (error, data) {
      if (error) {
        showError(
          summary,
          "Could not load the Archive. " + error.message,
          function () {
            loadOverview();
          },
          "/guide/archive.html",
        );
        return;
      }
      state.overview = parseOverview(data);
      renderSummary();
      if (callback) {
        callback();
      }
    });
  }

  function openDetail(card: CardView, extra?: Node[]): void {
    var existing = body.querySelector(".card-detail");
    if (existing) {
      existing.parentNode?.removeChild(existing);
    }
    var panel = detailPanel(card);
    if (extra) {
      var index: number;
      for (index = 0; index < extra.length; index += 1) {
        var node = extra[index];
        if (node) {
          panel.appendChild(node);
        }
      }
    }
    body.appendChild(panel);
    panel.scrollIntoView({ block: "nearest" });
  }

  function refreshAll(): void {
    loadOverview();
    if (active === "binder") {
      loadBinder();
    } else if (active === "catalog") {
      loadCatalog();
    } else if (active === "market") {
      loadMarket();
    } else if (active === "scratch") {
      loadScratch();
    } else if (active === "achievements") {
      loadAchievements();
    }
  }

  function showPullResult(result: PullResult): void {
    clearChildren(body);
    var panel = el("div", "panel pull-result");
    panel.appendChild(heading("Pull result", 2));
    panel.appendChild(
      paragraph(
        countLabel(result.batch_size, "pull", "pulls") + ", " +
          formatInteger(result.xp_cost) + " earned XP spent. " +
          "These cards are now in your binder. Select Inspect on a card for its details.",
        "muted small",
      ),
    );
    var grid = el("div", "card-grid pull-grid");
    result.outcomes.forEach(function (outcome, index) {
      if (!outcome) {
        return;
      }
      var tile = cardTile(outcome, function () {
        openDetail(outcome);
      });
      tile.className += " card-flip";
      tile.style.animationDelay = index * 120 + "ms";
      if (outcome.guarantee) {
        var guarantee = el("p", "card-guarantee");
        guarantee.textContent = humanize(outcome.guarantee);
        tile.querySelector(".card-body")?.appendChild(guarantee);
      }
      grid.appendChild(tile);
    });
    panel.appendChild(grid);
    panel.appendChild(renderPity(result.counters));
    var again = buttonEl("Pull again", "button", "button-primary");
    again.addEventListener("click", function () {
      renderPullTab();
    });
    panel.appendChild(again);
    body.appendChild(panel);
    if (state.overview) {
      state.overview.xp.earned = result.xp.earned;
      state.overview.xp.deterministic = result.xp.deterministic;
      state.overview.xp.spendable = result.xp.spendable;
      state.overview.xp.vouchers = result.vouchers_available;
      state.overview.counters = result.counters;
      renderSummary();
    }
    loadOverview();
  }

  function renderPity(counters: Counters): HTMLElement {
    var panel = el("div", "pity-panel");
    panel.appendChild(heading("Guarantee progress", 3));
    panel.appendChild(
      paragraph(
        "If a streak of pulls goes without a high-rarity card, a guarantee makes the next qualifying pull give you one. These counters show how close each guarantee is.",
        "muted small",
      ),
    );
    function line(label: string, misses: number, threshold: number): string {
      var remaining = threshold - misses;
      if (remaining <= 1) {
        return label + ": guaranteed on the next qualifying pull";
      }
      return label + ": " + remaining + " pulls until guaranteed";
    }
    panel.appendChild(paragraph(line("Rare or higher", counters.rare_misses, 8), "small"));
    panel.appendChild(paragraph(line("Epic or higher", counters.epic_misses, 25), "small"));
    panel.appendChild(paragraph(line("Legendary", counters.legendary_misses, 60), "small"));
    if (
      counters.pending_featured_common ||
      counters.pending_featured_uncommon ||
      counters.pending_featured_rare ||
      counters.pending_featured_epic ||
      counters.pending_featured_legendary
    ) {
      panel.appendChild(
        paragraph(
          "A featured card guarantee is waiting for one rarity. The next regular card of that rarity will be replaced by the featured card, and the system records and honours that guarantee.",
          "small muted",
        ),
      );
    }
    return panel;
  }

  function renderPullTab(): void {
    active = "pull";
    clearChildren(body);
    if (!state.overview) {
      loadOverview(renderPullTab);
      return;
    }
    var counters = state.overview.counters;
    var panel = el("div", "panel");
    panel.appendChild(heading("Pull cards", 2));
    panel.appendChild(
      paragraph(
        "Every pull gives you exactly one card. One pull costs 100 earned XP, five cost 500, and ten cost 1,000. The price is fixed in XP and does not depend on the DC exchange rate. When you choose a pull, the XP is spent right away, the cards are added to your binder, and the result appears below.",
        "muted small",
      ),
    );
    var xpTerm = termInfo("XP");
    if (xpTerm) {
      panel.appendChild(paragraph(xpTerm.label + ": " + xpTerm.description, "hint"));
    }
    var options = el("div", "pull-options");
    var choices: Array<[number, string, number]> = [
      [1, "Single pull", 100],
      [5, "Five pulls", 500],
      [10, "Ten pulls", 1000],
    ];
    var index: number;
    for (index = 0; index < choices.length; index += 1) {
      var choice = choices[index];
      if (!choice) {
        continue;
      }
      (function (current) {
        var button = buttonEl(
          current[1] + "  " + formatInteger(current[2]) + " XP",
          "button",
          "pull-button",
        );
        button.disabled = state.overview!.xp.earned < current[2];
        button.addEventListener("click", function () {
          button.disabled = true;
          button.textContent = "Pulling...";
          post<unknown>(
            "/archive/pulls",
            { batch_size: current[0] },
            function (error: ApiError | null, data) {
              if (error) {
                setNotice(feedback, error.message, "error");
                button.disabled = false;
                button.textContent =
                  current[1] + "  " + formatInteger(current[2]) + " XP";
                return;
              }
              var result = parsePullResult(data);
              if (!result) {
                setNotice(feedback, "The pull response was invalid.", "error");
                return;
              }
              setNotice(feedback, "", "error");
              showPullResult(result);
            },
            { idempotencyKey: generateIdempotencyKey() },
          );
        });
        options.appendChild(button);
      })(choice);
    }
    panel.appendChild(options);
    panel.appendChild(renderPity(counters));
    if (state.overview.xp.vouchers > 0) {
      var voucherPanel = el("div", "voucher-panel");
      voucherPanel.appendChild(heading("Selection vouchers", 3));
      voucherPanel.appendChild(
        paragraph(
          countLabel(state.overview.xp.vouchers, "unredeemed voucher",
                     "unredeemed vouchers") +
            ". A selection voucher lets you choose one eligible ordinary card of any rarity at no extra XP. The chosen card goes straight to your binder and the voucher is used up.",
          "small",
        ),
      );
      var redeem = buttonEl("Choose a card", "button", "button-primary");
      redeem.addEventListener("click", function () {
        renderVoucherPicker();
      });
      voucherPanel.appendChild(redeem);
      panel.appendChild(voucherPanel);
    }
    panel.appendChild(heading("Recent acquisitions", 2));
    if (state.overview.recent.length === 0) {
      panel.appendChild(
        paragraph("No cards yet. Pull a card above to start your collection.", "muted"),
      );
    } else {
      panel.appendChild(
        cardGrid(state.overview.recent, function (card) {
          openDetail(card);
        }),
      );
    }
    panel.appendChild(
      paragraph(
        "Published base probabilities: Common 55%, Uncommon 27%, Rare 13%, Epic 4%, Legendary 1%. Guarantees: Rare or higher within 8, Epic or higher within 25, Legendary within 60 consecutive qualifying pulls.",
        "muted small",
      ),
    );
    body.appendChild(panel);
  }

  function parsePullResult(data: unknown): PullResult | null {
    if (!isRecord(data)) {
      return null;
    }
    var outcomes: PullOutcome[] = [];
    if (Array.isArray(data["outcomes"])) {
      var source = data["outcomes"] as unknown[];
      var index: number;
      for (index = 0; index < source.length; index += 1) {
        var parsed = parseCard(source[index]);
        if (!parsed || !isRecord(source[index])) {
          continue;
        }
        var raw = source[index] as Record<string, unknown>;
        outcomes.push({
          ...parsed,
          ordinal: asNumber(raw["ordinal"]),
          featured: asBool(raw["featured"]),
          guarantee: text(raw, "guarantee"),
        });
      }
    }
    return {
      pull_id: text(data, "pull_id"),
      batch_size: asNumber(data["batch_size"]),
      xp_cost: asNumber(data["xp_cost"]),
      outcomes: outcomes,
      counters: parseCounters(data["counters"]),
      xp: parseXp(data["xp"]),
      vouchers_available: asNumber(data["vouchers_available"]),
    };
  }

  function renderVoucherPicker(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Redeem a selection voucher", 2));
    panel.appendChild(
      paragraph(
        "Pick one eligible ordinary card below. Redeeming uses the voucher right away and adds a copy of the chosen card to your binder at no XP cost.",
        "muted small",
      ),
    );
    var picker = selectEl("card_definition_id", []);
    panel.appendChild(formField("Card", picker));
    var status = alertBox();
    panel.appendChild(status);
    var redeem = buttonEl("Redeem voucher", "button", "button-primary");
    redeem.disabled = true;
    panel.appendChild(redeem);
    var back = buttonEl("Back", "button");
    back.addEventListener("click", renderPullTab);
    panel.appendChild(back);
    body.appendChild(panel);
    get<unknown>("/archive/vouchers", function (error, data) {
      if (error) {
        setNotice(status, error.message, "error");
        return;
      }
      var voucherId = "";
      if (isRecord(data) && Array.isArray(data["items"])) {
        var items = data["items"] as unknown[];
        var index: number;
        for (index = 0; index < items.length; index += 1) {
          var item = items[index];
          if (isRecord(item) && item["redeemed_at"] === null) {
            voucherId = text(item, "id");
            break;
          }
        }
      }
      if (!voucherId) {
        setNotice(status, "No unredeemed voucher was found.", "error");
        return;
      }
      get<unknown>(
        withQuery("/archive/cards", [
          ["scope", "ordinary"],
          ["limit", 200],
        ]),
        function (catalogError, catalogData) {
          if (catalogError) {
            setNotice(status, catalogError.message, "error");
            return;
          }
          var cards = parseCards(catalogData);
          var index: number;
          for (index = 0; index < cards.length; index += 1) {
            var card = cards[index];
            if (!card) {
              continue;
            }
            var option = document.createElement("option");
            option.value = card.id;
            option.textContent =
              card.name + " (" + humanize(card.rarity) + ")";
            picker.appendChild(option);
          }
          redeem.disabled = cards.length === 0;
          redeem.addEventListener("click", function () {
            redeem.disabled = true;
            post<unknown>(
              "/archive/vouchers/" + encodeURIComponent(voucherId) + "/redeem",
              { card_definition_id: picker.value },
              function (redeemError, redeemData) {
                if (redeemError) {
                  setNotice(status, redeemError.message, "error");
                  redeem.disabled = false;
                  return;
                }
                var instance = isRecord(redeemData)
                  ? parseCard(redeemData["instance"])
                  : null;
                setNotice(
                  status,
                  instance
                    ? instance.name + " joined your binder."
                    : "Voucher redeemed.",
                  "success",
                );
                loadOverview();
              },
              { idempotencyKey: generateIdempotencyKey() },
            );
          });
        },
      );
    });
  }

  function loadBinder(): void {
    showLoading(body, "Loading binder...");
    get<unknown>(
      withQuery("/archive/binder", [
        ["limit", 200],
        ["offset", 0],
      ]),
      function (error, data) {
        if (error) {
          showError(
            body,
            "Could not load your binder. " + error.message,
            loadBinder,
            "/guide/archive.html",
          );
          return;
        }
        state.binder = parseCards(data);
        clearChildren(body);
        body.appendChild(
          paragraph(
            "Your binder holds the individual cards you own. Each copy is a separate card you can inspect, customize, trade, or dismantle for fragments.",
            "muted small",
          ),
        );
        if (state.binder.length === 0) {
          body.appendChild(
            paragraph(
              "Your binder is empty. Pull a card on the Pull tab or buy one from the Catalog to start your collection.",
              "muted",
            ),
          );
          return;
        }
        body.appendChild(
          paragraph(
            countLabel(state.binder.length, "card instance", "card instances") +
              " in the binder.",
            "muted small",
          ),
        );
        body.appendChild(
          cardGrid(state.binder, function (card) {
            openInstanceDetail(card);
          }),
        );
      },
    );
  }

  function openInstanceDetail(card: CardView): void {
    var actions: Node[] = [];
    var status = alertBox();
    actions.push(status);
    actions.push(
      paragraph(
        "Dismantling turns this card copy into fragments used to craft other cards. Customizing changes how the card looks and costs XP; it does not change collection progress. Listing puts the card on the card market for XP and locks it until the listing is sold or cancelled.",
        "muted small",
      ),
    );
    if (card.tradable && !card.locked && card.instance_id) {
      var dismantle = buttonEl(
        "Dismantle for " +
          countLabel(card.fragment_yield, "fragment", "fragments"),
        "button",
        "button-danger",
      );
      dismantle.addEventListener("click", function () {
        dismantle.disabled = true;
        post<unknown>(
          "/archive/instances/" + encodeURIComponent(card.instance_id!) + "/dismantle",
          {},
          function (error) {
            if (error) {
              setNotice(status, error.message, "error");
              dismantle.disabled = false;
              return;
            }
            setNotice(status, "Card dismantled.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      actions.push(dismantle);
    } else if (card.locked) {
      actions.push(
        paragraph("This card is listed or reserved and cannot be dismantled.", "muted small"),
      );
    }
    if (card.instance_id) {
      var treatment = selectEl("treatment", [
        { value: "INSCRIPTION", label: "Personal inscription (30 XP)" },
        { value: "FRAME", label: "Alternative frame (60 XP)" },
        { value: "REFINED", label: "Refined treatment (100 XP)" },
        { value: "FOIL", label: "Standard foil (150 XP)" },
        { value: "ENGRAVED", label: "Engraved treatment (250 XP)" },
        { value: "MASTERWORK", label: "Masterwork treatment (500 XP)" },
        { value: "ILLUMINATED", label: "Illuminated treatment (1000 XP)" },
      ]);
      actions.push(formField("Customize", treatment));
      var inscription = inputEl("inscription", "text");
      inscription.setAttribute("maxlength", "120");
      actions.push(formField("Inscription", inscription, "Only used by the inscription treatment."));
      var customize = buttonEl("Apply customization", "button");
      customize.addEventListener("click", function () {
        customize.disabled = true;
        post<unknown>(
          "/archive/instances/" + encodeURIComponent(card.instance_id!) + "/customize",
          { treatment: treatment.value, inscription: inscription.value },
          function (error) {
            customize.disabled = false;
            if (error) {
              setNotice(status, error.message, "error");
              return;
            }
            setNotice(status, "Customization applied.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      actions.push(customize);

      if (featureEnabled("card_market")) {
        var price = inputEl("price_xp", "number");
        price.setAttribute("min", "1");
        actions.push(
          formField(
            "List on the card market",
            price,
            "Whole XP price. Buyers pay this price, and the card stays locked while listed.",
          ),
        );
        var list = buttonEl("List card", "button");
        list.addEventListener("click", function () {
          setNotice(status, "", "error");
          var priceResult = parsePositiveInteger(price.value);
          if (!priceResult.ok) {
            setNotice(status, priceResult.message, "error");
            price.focus();
            return;
          }
          if (priceResult.value > 1000000000) {
            setNotice(status, "Price must be 1000000000 XP or less.", "error");
            price.focus();
            return;
          }
          list.disabled = true;
          post<unknown>(
            "/card-market/listings",
            { instance_id: card.instance_id, price_xp: priceResult.value },
            function (error) {
              list.disabled = false;
              if (error) {
                setNotice(status, error.message, "error");
                return;
              }
              setNotice(status, "Listing created.", "success");
              refreshAll();
            },
            { idempotencyKey: generateIdempotencyKey() },
          );
        });
        actions.push(list);
      }
    }
    openDetail(card, actions);
  }

  function loadCatalog(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Card catalog", 2));
    panel.appendChild(
      paragraph(
        "The catalog lists every card in the Archive, including cards you do not own yet. Buy a copy with earned XP, craft one with fragments and XP, or add it to your wishlist for later. Choose Inspect to see the details and actions for a card.",
        "muted small",
      ),
    );
    var filters = el("div", "filter-row");
    var collection = selectEl("collection", [{ value: "", label: "All collections" }]);
    var rarity = selectEl("rarity", [
      { value: "", label: "All rarities" },
      { value: "COMMON", label: "Common" },
      { value: "UNCOMMON", label: "Uncommon" },
      { value: "RARE", label: "Rare" },
      { value: "EPIC", label: "Epic" },
      { value: "LEGENDARY", label: "Legendary" },
    ]);
    var ownership = selectEl("ownership", [
      { value: "all", label: "All cards" },
      { value: "owned", label: "Owned" },
      { value: "missing", label: "Missing" },
    ]);
    var search = inputEl("search", "search");
    search.setAttribute("placeholder", "Search name or knowledge");
    filters.appendChild(formField("Collection", collection));
    filters.appendChild(formField("Rarity", rarity));
    filters.appendChild(formField("Ownership", ownership));
    filters.appendChild(formField("Search", search));
    panel.appendChild(filters);
    var results = el("div");
    panel.appendChild(results);
    body.appendChild(panel);

    state.overview?.collections.forEach(function (item) {
      var option = document.createElement("option");
      option.value = item.code;
      option.textContent = item.name;
      collection.appendChild(option);
    });

    function load(): void {
      showLoading(results, "Loading catalog...");
      get<unknown>(
        withQuery("/archive/cards", [
          ["collection", collection.value],
          ["rarity", rarity.value],
          ["ownership", ownership.value],
          ["search", search.value.trim()],
          ["scope", "all"],
          ["limit", 200],
        ]),
        function (error, data) {
          if (error) {
            showError(
              results,
              "Could not load the card catalog. " + error.message,
              load,
              "/guide/archive.html",
            );
            return;
          }
          var cards = parseCards(data);
          clearChildren(results);
          if (cards.length === 0) {
            results.appendChild(
              paragraph(
                "No cards match these filters. Clear the search or choose All collections and All rarities to see more.",
                "muted",
              ),
            );
            return;
          }
          results.appendChild(
            paragraph(
              countLabel(cards.length, "card", "cards") + " shown.",
              "muted small",
            ),
          );
          results.appendChild(
            cardGrid(cards, function (card) {
              openCatalogDetail(card);
            }),
          );
        },
      );
    }
    collection.addEventListener("change", load);
    rarity.addEventListener("change", load);
    ownership.addEventListener("change", load);
    search.addEventListener("input", function () {
      window.clearTimeout((search as unknown as { timer: number }).timer);
      (search as unknown as { timer: number }).timer = window.setTimeout(load, 250);
    });
    load();
  }

  function openCatalogDetail(card: CardView): void {
    var actions: Node[] = [];
    var status = alertBox();
    actions.push(status);
    if (card.achievement_only) {
      actions.push(
        paragraph(
          "This achievement card is account-bound and cannot be bought or crafted. You can still add it to your wishlist.",
          "muted small",
        ),
      );
    } else {
      actions.push(
        paragraph(
          "Buying adds a new copy to your binder right away for XP. Crafting consumes fragments and XP to create a copy. Adding to your wishlist only marks the card; it does not reserve or buy it.",
          "muted small",
        ),
      );
    }
    if (card.purchasable && !card.achievement_only) {
      var buy = buttonEl(
        "Buy for " + formatInteger(card.direct_price_xp) + " XP",
        "button",
        "button-primary",
      );
      buy.addEventListener("click", function () {
        buy.disabled = true;
        post<unknown>(
          "/archive/cards/" + encodeURIComponent(card.id) + "/purchase",
          {},
          function (error) {
            if (error) {
              setNotice(status, error.message, "error");
              buy.disabled = false;
              return;
            }
            setNotice(status, card.name + " joined your binder.", "success");
            loadOverview();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      actions.push(buy);
    }
    if (!card.achievement_only) {
      var craft = buttonEl(
        "Craft for " + formatInteger(card.craft_fragments) + " fragments and " +
          formatInteger(card.craft_xp) + " XP",
        "button",
      );
      craft.addEventListener("click", function () {
        craft.disabled = true;
        post<unknown>(
          "/archive/craft",
          { card_definition_id: card.id },
          function (error) {
            craft.disabled = false;
            if (error) {
              setNotice(status, error.message, "error");
              return;
            }
            setNotice(status, card.name + " crafted.", "success");
            loadOverview();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      actions.push(craft);
    }
    var wish = buttonEl(card.wishlisted ? "Remove from wishlist" : "Add to wishlist", "button");
    wish.addEventListener("click", function () {
      wish.disabled = true;
      post<unknown>(
        "/archive/wishlist",
        { card_definition_id: card.id, wanted: !card.wishlisted },
        function (error) {
          wish.disabled = false;
          if (error) {
            setNotice(status, error.message, "error");
            return;
          }
          setNotice(status, "Wishlist updated.", "success");
          card.wishlisted = !card.wishlisted;
          wish.textContent = card.wishlisted ? "Remove from wishlist" : "Add to wishlist";
        },
      );
    });
    actions.push(wish);
    openDetail(card, actions);
  }

  function loadMarket(): void {
    if (!featureEnabled("card_market")) {
      showEmpty(body, "The card market is turned off for this club.");
      return;
    }
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Card market", 2));
    panel.appendChild(
      paragraph(
        "Buy and sell cards with other members using XP. A seller lists a card at a whole XP price and a buyer pays that price. The marketplace keeps a 5% fee, rounded up, which is permanently removed from the XP economy. Offers let a buyer propose a price that the owner can accept, reject, or counter. Direct swaps exchange two exact card copies at once.",
        "muted small",
      ),
    );
    var content = el("div");
    panel.appendChild(content);
    body.appendChild(panel);

    get<unknown>("/card-market/listings?limit=100", function (error, data) {
      if (error) {
        showError(
          content,
          "Could not load the card market. " + error.message,
          loadMarket,
          "/guide/archive.html",
        );
        return;
      }
      var listings = parseListings(data);
      clearChildren(content);
      content.appendChild(heading("Active listings", 3));
      if (listings.length === 0) {
        content.appendChild(
          paragraph(
            "No active listings. List an owned card from your binder to start selling.",
            "muted",
          ),
        );
      } else {
        var index: number;
        for (index = 0; index < listings.length; index += 1) {
          var listing = listings[index];
          if (!listing) {
            continue;
          }
          content.appendChild(renderListing(listing));
        }
      }
      loadMyListings(content);
      loadOffers(content);
      loadSwaps(content);
      loadSales(content);
    });
  }

  interface Listing {
    id: string;
    price_xp: number;
    status: string;
    instance_id: string;
    name: string;
    rarity: string;
    art_style: string;
    accent_color: string;
    seller_username: string;
    fee_xp: number | null;
    seller_xp: number | null;
    sold_at: string | null;
  }

  function parseListings(data: unknown): Listing[] {
    var items: Listing[] = [];
    if (!isRecord(data) || !Array.isArray(data["items"])) {
      return items;
    }
    var source = data["items"] as unknown[];
    var index: number;
    for (index = 0; index < source.length; index += 1) {
      var raw = source[index];
      if (!isRecord(raw)) {
        continue;
      }
      items.push({
        id: text(raw, "id"),
        price_xp: asNumber(raw["price_xp"]),
        status: text(raw, "status"),
        instance_id: text(raw, "instance_id"),
        name: text(raw, "name"),
        rarity: text(raw, "rarity"),
        art_style: text(raw, "art_style"),
        accent_color: text(raw, "accent_color") || "#3255A4",
        seller_username: text(raw, "seller_username"),
        fee_xp:
          raw["fee_xp"] === null || typeof raw["fee_xp"] === "undefined"
            ? null
            : asNumber(raw["fee_xp"]),
        seller_xp:
          raw["seller_xp"] === null || typeof raw["seller_xp"] === "undefined"
            ? null
            : asNumber(raw["seller_xp"]),
        sold_at:
          typeof raw["sold_at"] === "string" ? (raw["sold_at"] as string) : null,
      });
    }
    return items;
  }

  function renderListing(listing: Listing): HTMLElement {
    var row = el("div", "market-row");
    var info = el("div", "market-info");
    info.appendChild(el("strong", "")).textContent = listing.name;
    info.appendChild(
      paragraph(
        humanize(listing.rarity) + "  seller " + listing.seller_username,
        "muted small",
      ),
    );
    row.appendChild(info);
    var price = el("span", "market-price");
    price.textContent = formatInteger(listing.price_xp) + " XP";
    row.appendChild(price);
    var actions = el("div", "market-actions");
    if (listing.seller_username === currentUsername()) {
      row.appendChild(actions);
      return row;
    }
    var buy = buttonEl("Buy", "button", "button-primary");
    buy.addEventListener("click", function () {
      buy.disabled = true;
      post<unknown>(
        "/card-market/listings/" + encodeURIComponent(listing.id) + "/buy",
        {},
        function (error) {
          if (error) {
            setNotice(feedback, error.message, "error");
            buy.disabled = false;
            return;
          }
          setNotice(feedback, "Card purchased.", "success");
          loadOverview();
          loadMarket();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
    actions.appendChild(buy);
    row.appendChild(actions);
    return row;
  }

  function currentUsername(): string {
    return getSession() ? getSession()!.member.username : "";
  }

  function loadMyListings(parent: HTMLElement): void {
    var section = el("div", "market-section");
    section.appendChild(heading("My listings", 3));
    parent.appendChild(section);
    get<unknown>("/card-market/listings/mine", function (error, data) {
      if (error) {
        section.appendChild(paragraph(error.message, "muted"));
        return;
      }
      var listings = parseListings(data);
      var active = listings.filter(function (item) {
        return item.status === "ACTIVE";
      });
      if (active.length === 0) {
        section.appendChild(
          paragraph(
            "No active listings of your own. Open a card in your binder to list it on the market.",
            "muted",
          ),
        );
        return;
      }
      active.forEach(function (listing) {
        var row = el("div", "market-row");
        var info = el("div", "market-info");
        info.appendChild(el("strong", "")).textContent = listing.name;
        info.appendChild(
          paragraph(formatInteger(listing.price_xp) + " XP", "muted small"),
        );
        row.appendChild(info);
        var cancel = buttonEl("Cancel listing", "button", "button-danger");
        cancel.addEventListener("click", function () {
          cancel.disabled = true;
          post<unknown>(
            "/card-market/listings/" + encodeURIComponent(listing.id) + "/cancel",
            {},
            function (error) {
              if (error) {
                setNotice(feedback, error.message, "error");
                cancel.disabled = false;
                return;
              }
              setNotice(feedback, "Listing cancelled.", "success");
              loadMarket();
            },
          );
        });
        row.appendChild(cancel);
        section.appendChild(row);
      });
    });
  }

  function loadOffers(parent: HTMLElement): void {
    var section = el("div", "market-section");
    section.appendChild(heading("Offers", 3));
    section.appendChild(
      paragraph(
        "Received offers are waiting for you; sent offers are waiting for the other member. Accept agrees to the price, Reject declines it, and Counter on an offer you received proposes a different whole XP price for the buyer to answer.",
        "muted small",
      ),
    );
    parent.appendChild(section);
    get<unknown>("/card-market/offers", function (error, data) {
      if (error) {
        section.appendChild(paragraph(error.message, "muted"));
        return;
      }
      var received = isRecord(data) ? data["received"] : null;
      var sent = isRecord(data) ? data["sent"] : null;
      renderOfferList(section, "Received", received);
      renderOfferList(section, "Sent", sent);
    });
  }

  function renderOfferList(parent: HTMLElement, label: string, source: unknown): void {
    parent.appendChild(heading(label, 4));
    if (!Array.isArray(source) || source.length === 0) {
      parent.appendChild(paragraph("None.", "muted"));
      return;
    }
    var current = getSession();
    var currentUser = current ? current.member.username : "";
    var items = source as unknown[];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var raw = items[index];
      if (!isRecord(raw)) {
        continue;
      }
      var offerStatus = text(raw, "status");
      var offerType = text(raw, "offer_type");
      var buyerUsername = text(raw, "buyer_username");
      var ownerUsername = text(raw, "owner_username");
      var row = el("div", "market-row");
      var info = el("div", "market-info");
      info.appendChild(el("strong", "")).textContent = text(raw, "name");
      var detail =
        buyerUsername + " offered " +
          formatInteger(asNumber(raw["price_xp"])) + " XP to " + ownerUsername;
      var counterPrice = raw["counter_price_xp"];
      if (typeof counterPrice === "number" || typeof counterPrice === "string") {
        detail += "  counter " + formatInteger(asNumber(counterPrice)) + " XP";
      }
      detail += "  " + humanize(offerType) + "  " + humanize(offerStatus);
      info.appendChild(paragraph(detail, "muted small"));
      row.appendChild(info);
      if (offerStatus === "PENDING") {
        var isBuyerOffer = offerType === "BUYER_OFFER";
        var addressedToMe =
          !!currentUser &&
          (isBuyerOffer ? ownerUsername === currentUser : buyerUsername === currentUser);
        if (addressedToMe) {
          var accept = buttonEl("Accept", "button", "button-primary");
          var reject = buttonEl("Reject", "button");
          var counter = buttonEl("Counter", "button");
          var offerContext =
            text(raw, "name") + ": " + buyerUsername + " offered " +
            formatInteger(asNumber(raw["price_xp"])) + " XP to " + ownerUsername + ".";
          (function (offerId: string, allowCounter: boolean, context: string) {
            var buttons = allowCounter ? [accept, reject, counter] : [accept, reject];
            function setDisabled(disabled: boolean): void {
              var buttonIndex: number;
              for (buttonIndex = 0; buttonIndex < buttons.length; buttonIndex += 1) {
                var button = buttons[buttonIndex];
                if (button) {
                  button.disabled = disabled;
                }
              }
            }
            function respond(action: string, counterPriceXp: number): void {
              setDisabled(true);
              var payload: { [key: string]: unknown } = { action: action };
              if (action === "counter") {
                payload["counter_price_xp"] = counterPriceXp;
              }
              post<unknown>(
                "/card-market/offers/" + encodeURIComponent(offerId) + "/respond",
                payload,
                function (error) {
                  setDisabled(false);
                  if (error) {
                    setNotice(feedback, error.message, "error");
                    return;
                  }
                  setNotice(feedback, "Offer " + action + "ed.", "success");
                  loadMarket();
                },
                { idempotencyKey: generateIdempotencyKey() },
              );
            }
            accept.addEventListener("click", function () {
              respond("accept", 0);
            });
            reject.addEventListener("click", function () {
              respond("reject", 0);
            });
            if (allowCounter) {
              counter.addEventListener("click", function () {
                promptForText(
                  {
                    title: "Counter the offer",
                    message:
                      "Propose a different price back to the buyer. They can then accept or reject your counter.",
                    details: [context],
                    confirmLabel: "Send counter",
                    cancelLabel: "Cancel",
                    fields: [
                      {
                        name: "counter_price_xp",
                        label: "Counter price in whole XP",
                        type: "text",
                        inputMode: "numeric",
                        hint: "Enter a whole number from 1 to 1000000000 XP.",
                        required: true,
                      },
                    ],
                  },
                  function (value) {
                    if (value === null) {
                      return;
                    }
                    var parsed = parsePositiveInteger(value);
                    if (!parsed.ok) {
                      setNotice(feedback, parsed.message, "error");
                      return;
                    }
                    if (parsed.value > 1000000000) {
                      setNotice(feedback, "Counter price must be 1000000000 XP or less.", "error");
                      return;
                    }
                    respond("counter", parsed.value);
                  },
                );
              });
            }
          })(text(raw, "id"), isBuyerOffer, offerContext);
          row.appendChild(accept);
          row.appendChild(reject);
          if (isBuyerOffer) {
            row.appendChild(counter);
          }
        } else {
          info.appendChild(
            paragraph(
              isBuyerOffer
                ? "Waiting for the card owner to respond."
                : "Waiting for the buyer to respond.",
              "muted small",
            ),
          );
        }
      }
      parent.appendChild(row);
    }
  }

  function loadSwaps(parent: HTMLElement): void {
    var section = el("div", "market-section");
    section.appendChild(heading("Direct swaps", 3));
    section.appendChild(
      paragraph(
        "A swap trades one card from your binder for one exact card copy owned by another member. Both cards move together, or neither does. Choose one of your unlocked cards and enter the other card's instance id to propose a swap.",
        "muted small",
      ),
    );
    parent.appendChild(section);
    var formHost = el("div");
    section.appendChild(formHost);
    get<unknown>(
      withQuery("/archive/binder", [
        ["limit", 200],
        ["offset", 0],
      ]),
      function (binderError, binderData) {
        if (binderError) {
          showError(
            formHost,
            "Could not load your binder for swap proposals. " + binderError.message,
            loadMarket,
            "/guide/archive.html",
          );
          return;
        }
        var owned = parseCards(binderData).filter(function (card) {
          return !!card.instance_id && !card.locked && card.tradable;
        });
        if (owned.length === 0) {
          formHost.appendChild(
            paragraph(
              "You need an unlocked, tradable card in your binder to propose a swap.",
              "muted small",
            ),
          );
          return;
        }
        var offeredOptions = owned.map(function (card) {
          return {
            value: card.instance_id!,
            label: card.name + (card.treatment ? " (" + card.treatment + ")" : ""),
          };
        });
        var offeredSelect = selectEl("offered_instance_id", offeredOptions);
        var requestedInput = inputEl("requested_instance_id", "text");
        var propose = buttonEl("Propose swap", "button");
        var swapStatus = alertBox();
        formHost.appendChild(formField("Your card", offeredSelect));
        formHost.appendChild(
          formField(
            "Requested card instance id",
            requestedInput,
            "The exact instance id of another member's unlocked card.",
          ),
        );
        formHost.appendChild(propose);
        formHost.appendChild(swapStatus);
        propose.addEventListener("click", function () {
          setNotice(swapStatus, "", "error");
          var offeredId = offeredSelect.value;
          var requestedId = requestedInput.value.trim();
          if (!requestedId) {
            setNotice(swapStatus, "Enter the requested card instance id.", "error");
            requestedInput.focus();
            return;
          }
          if (offeredId === requestedId) {
            setNotice(swapStatus, "Choose two different cards for a swap.", "error");
            requestedInput.focus();
            return;
          }
          propose.disabled = true;
          post<unknown>(
            "/card-market/swaps",
            { offered_instance_id: offeredId, requested_instance_id: requestedId },
            function (error) {
              propose.disabled = false;
              if (error) {
                setNotice(swapStatus, error.message, "error");
                return;
              }
              setNotice(swapStatus, "Swap proposed.", "success");
              requestedInput.value = "";
              loadMarket();
            },
            { idempotencyKey: generateIdempotencyKey() },
          );
        });
      },
    );
    get<unknown>("/card-market/swaps", function (error, data) {
      if (error) {
        section.appendChild(paragraph(error.message, "muted"));
        return;
      }
      if (!isRecord(data) || !Array.isArray(data["items"]) || data["items"].length === 0) {
        section.appendChild(
          paragraph(
            "No swap proposals yet. Propose one above; swaps transfer both exact card copies together or neither.",
            "muted",
          ),
        );
        return;
      }
      var items = data["items"] as unknown[];
      var swapSession = getSession();
      var swapUsername = swapSession ? swapSession.member.username : "";
      var swapMemberId = swapSession && swapSession.member.id ? swapSession.member.id : "";
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var raw = items[index];
        if (!isRecord(raw)) {
          continue;
        }
        var row = el("div", "market-row");
        var info = el("div", "market-info");
        info.appendChild(el("strong", "")).textContent =
          text(raw, "offered_card") + " for " + text(raw, "requested_card");
        info.appendChild(
          paragraph(
            humanize(text(raw, "status")) + "  " +
              text(raw, "initiator_username") + " to " +
              text(raw, "recipient_username"),
            "muted small",
          ),
        );
        row.appendChild(info);
        var recipientMemberId = text(raw, "recipient_member_id");
        var isRecipient =
          !!swapUsername &&
          (recipientMemberId
            ? !!swapMemberId && recipientMemberId === swapMemberId
            : text(raw, "recipient_username") === swapUsername);
        if (text(raw, "status") === "PENDING" && isRecipient) {
          var accept = buttonEl("Accept", "button", "button-primary");
          var reject = buttonEl("Reject", "button");
          (function (swapId: string) {
            function setSwapDisabled(disabled: boolean): void {
              accept.disabled = disabled;
              reject.disabled = disabled;
            }
            function respond(action: string): void {
              setSwapDisabled(true);
              post<unknown>(
                "/card-market/swaps/" + encodeURIComponent(swapId) + "/respond",
                { action: action },
                function (error) {
                  setSwapDisabled(false);
                  if (error) {
                    setNotice(feedback, error.message, "error");
                    return;
                  }
                  setNotice(feedback, "Swap " + action + "ed.", "success");
                  loadMarket();
                },
                { idempotencyKey: generateIdempotencyKey() },
              );
            }
            accept.addEventListener("click", function () {
              respond("accept");
            });
            reject.addEventListener("click", function () {
              respond("reject");
            });
          })(text(raw, "id"));
          row.appendChild(accept);
          row.appendChild(reject);
        } else if (text(raw, "status") === "PENDING") {
          info.appendChild(
            paragraph("Waiting for the recipient to respond.", "muted small"),
          );
        }
        section.appendChild(row);
      }
    });
  }

  function loadSales(parent: HTMLElement): void {
    var section = el("div", "market-section");
    section.appendChild(heading("Completed sales", 3));
    parent.appendChild(section);
    get<unknown>("/card-market/sales?limit=20", function (error, data) {
      if (error) {
        section.appendChild(paragraph(error.message, "muted"));
        return;
      }
      var listings = parseListings(data);
      if (listings.length === 0) {
        section.appendChild(paragraph("No completed sales yet.", "muted"));
        return;
      }
      var index: number;
      for (index = 0; index < listings.length; index += 1) {
        var listing = listings[index];
        if (!listing) {
          continue;
        }
        var row = el("div", "market-row");
        var info = el("div", "market-info");
        info.appendChild(el("strong", "")).textContent = listing.name;
        info.appendChild(
          paragraph(
            formatInteger(listing.price_xp) + " XP, fee " +
              formatInteger(listing.fee_xp === null ? 0 : listing.fee_xp) +
              " XP, seller received " +
              formatInteger(listing.seller_xp === null ? 0 : listing.seller_xp) +
              " XP",
            "muted small",
          ),
        );
        row.appendChild(info);
        section.appendChild(row);
      }
    });
  }

  function loadScratch(): void {
    showLoading(body, "Loading scratch cards...");
    get<unknown>("/archive/scratch", function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load scratch cards. " + error.message,
          loadScratch,
          "/guide/archive.html",
        );
        return;
      }
      var items: ScratchItem[] = [];
      if (isRecord(data) && Array.isArray(data["items"])) {
        var source = data["items"] as unknown[];
        var index: number;
        for (index = 0; index < source.length; index += 1) {
          var raw = source[index];
          if (!isRecord(raw)) {
            continue;
          }
          items.push({
            id: text(raw, "id"),
            week_start: text(raw, "week_start"),
            status: text(raw, "status"),
            outcome_type:
              typeof raw["outcome_type"] === "string"
                ? (raw["outcome_type"] as string)
                : null,
            outcome_xp: asNumber(raw["outcome_xp"]),
            outcome_fragments: asNumber(raw["outcome_fragments"]),
            outcome_treatment: text(raw, "outcome_treatment"),
            revealed_at:
              typeof raw["revealed_at"] === "string"
                ? (raw["revealed_at"] as string)
                : null,
          });
        }
      }
      clearChildren(body);
      var panel = el("div", "panel");
      panel.appendChild(heading("Scratch cards", 2));
      panel.appendChild(
        paragraph(
          "Scratch cards are weekly rewards for taking part. You earn one per week for a qualifying contribution, and the outcome is fixed before you reveal it. Choose Scratch to reveal the outcome and add it to your account.",
          "muted small",
        ),
      );
      if (items.length === 0) {
        panel.appendChild(
          paragraph(
            "No scratch cards yet. A qualifying contribution earns one each week.",
            "muted",
          ),
        );
      }
      items.forEach(function (item) {
        var row = el("div", "scratch-row" + (item.status === "REVEALED" ? " revealed" : ""));
        var info = el("div", "scratch-info");
        info.appendChild(el("strong", "")).textContent = "Week of " + item.week_start;
        if (item.status === "REVEALED") {
          info.appendChild(
            paragraph(
              humanize(item.outcome_type || "") +
                (item.outcome_xp ? "  " + formatInteger(item.outcome_xp) + " XP" : "") +
                (item.outcome_fragments
                  ? "  " + formatInteger(item.outcome_fragments) + " fragments"
                  : "") +
                (item.outcome_treatment ? "  " + humanize(item.outcome_treatment) : ""),
              "muted small",
            ),
          );
        } else {
          var reveal = buttonEl("Scratch", "button", "button-primary");
          reveal.addEventListener("click", function () {
            reveal.disabled = true;
            post<unknown>(
              "/archive/scratch/" + encodeURIComponent(item.id) + "/reveal",
              {},
              function (error, result) {
                if (error) {
                  setNotice(feedback, error.message, "error");
                  reveal.disabled = false;
                  return;
                }
                var type = isRecord(result) ? text(result, "outcome_type") : "";
                setNotice(feedback, "Revealed: " + humanize(type), "success");
                loadScratch();
                loadOverview();
              },
            );
          });
          info.appendChild(reveal);
        }
        row.appendChild(info);
        panel.appendChild(row);
      });
      body.appendChild(panel);
    });
  }

  function loadAchievements(): void {
    showLoading(body, "Loading achievements...");
    get<unknown>("/archive/achievements", function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load achievements. " + error.message,
          loadAchievements,
          "/guide/archive.html",
        );
        return;
      }
      var items: AchievementItem[] = [];
      if (isRecord(data) && Array.isArray(data["items"])) {
        var source = data["items"] as unknown[];
        var index: number;
        for (index = 0; index < source.length; index += 1) {
          var raw = source[index];
          if (!isRecord(raw)) {
            continue;
          }
          items.push({
            code: text(raw, "code"),
            name: text(raw, "name"),
            description: text(raw, "description"),
            category: text(raw, "category"),
            awarded: asBool(raw["awarded"]),
            card_name:
              typeof raw["card_name"] === "string"
                ? (raw["card_name"] as string)
                : null,
            card_rarity:
              typeof raw["card_rarity"] === "string"
                ? (raw["card_rarity"] as string)
                : null,
          });
        }
      }
      clearChildren(body);
      var panel = el("div", "panel");
      panel.appendChild(heading("Achievements", 2));
      panel.appendChild(
        paragraph(
          "Achievements record verified accomplishments on your account, and some award an account-bound card. Achievement cards cannot be bought, sold, or dismantled.",
          "muted small",
        ),
      );
      if (items.length === 0) {
        panel.appendChild(
          paragraph(
            "No achievements are defined yet. They appear here when unlocked through verified contributions.",
            "muted",
          ),
        );
      }
      var grid = el("div", "achievement-grid");
      items.forEach(function (item) {
        var row = el("div", "achievement-row" + (item.awarded ? " awarded" : ""));
        var info = el("div", "achievement-info");
        info.appendChild(el("strong", "")).textContent = item.name;
        info.appendChild(paragraph(item.description, "muted small"));
        info.appendChild(
          paragraph(
            humanize(item.category) +
              (item.card_name ? "  " + item.card_name : "") +
              (item.awarded ? "  Unlocked" : ""),
            "small",
          ),
        );
        row.appendChild(info);
        grid.appendChild(row);
      });
      panel.appendChild(grid);
      if (hasAnyRole(["ARCHIVE_ADMIN", "ADMIN"])) {
        panel.appendChild(heading("Grant a manual achievement", 3));
        panel.appendChild(
          paragraph(
            "Manual grants award an achievement to a member right away without waiting for the automatic check. Enter the exact member username and achievement code, plus a reference to the evidence.",
            "muted small",
          ),
        );
        var form = el("div", "grant-form");
        var username = inputEl("username", "text");
        var code = inputEl("code", "text");
        var evidence = inputEl("evidence", "text");
        form.appendChild(formField("Member username", username));
        form.appendChild(formField("Achievement code", code));
        form.appendChild(formField("Evidence reference", evidence));
        var grant = buttonEl("Grant achievement", "button", "button-primary");
        var status = alertBox();
        grant.addEventListener("click", function () {
          grant.disabled = true;
          post<unknown>(
            "/archive/achievements/" + encodeURIComponent(code.value.trim()) + "/grant",
            { username: username.value.trim(), evidence: evidence.value.trim() },
            function (error) {
              grant.disabled = false;
              if (error) {
                setNotice(status, error.message, "error");
                return;
              }
              setNotice(status, "Achievement granted.", "success");
              loadAchievements();
            },
          );
        });
        form.appendChild(grant);
        form.appendChild(status);
        panel.appendChild(form);
      }
      body.appendChild(panel);
    });
  }

  function addTab(id: string, label: string, render: () => void): void {
    var button = buttonEl(label, "button", "tab");
    button.setAttribute("role", "tab");
    button.setAttribute("aria-selected", id === active ? "true" : "false");
    button.addEventListener("click", function () {
      active = id;
      var children = tabsEl.childNodes;
      var index: number;
      for (index = 0; index < children.length; index += 1) {
        var child = children[index];
        if (child && child.nodeType === 1) {
          (child as HTMLElement).setAttribute(
            "aria-selected",
            (child as HTMLElement).getAttribute("data-tab") === id ? "true" : "false",
          );
        }
      }
      render();
    });
    button.setAttribute("data-tab", id);
    tabsEl.appendChild(button);
    tabs.push({ id: id, label: label, render: render });
  }

  addTab("pull", "Pull", renderPullTab);
  addTab("binder", "Binder", loadBinder);
  addTab("catalog", "Catalog", loadCatalog);
  if (featureEnabled("card_market")) {
    addTab("market", "Card market", loadMarket);
  }
  addTab("scratch", "Scratch cards", loadScratch);
  addTab("achievements", "Achievements", loadAchievements);

  loadOverview(renderPullTab);
}
