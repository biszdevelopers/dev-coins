import { featureEnabled, hasAnyRole } from "./application";
import { observeActions, setActionSection } from "./actions";
import { clearChildren, el, linkEl, paragraph, textEl } from "./dom";
import { isRecord, readString } from "./json";

interface DirtyElement extends HTMLElement {
  __dcmsDirty?: boolean;
}

export interface SectionDefinition {
  id: string;
  label: string;
  description?: string;
  keywords?: string;
  group?: string;
  guide?: string;
  simplePrimary?: boolean;
  feature?: string;
  roles?: string[];
  load: (container: HTMLElement) => void;
  leave?: () => void;
}

interface GuideEntry {
  title: string;
  url: string;
  summary?: string;
  section?: string;
}

interface NavGroup {
  id: string;
  label: string;
}

var GROUPS: NavGroup[] = [
  { id: "start", label: "Start" },
  { id: "money", label: "Money" },
  { id: "contribute", label: "Contribute" },
  { id: "learn", label: "Learn and collect" },
  { id: "you", label: "Your account" },
  { id: "staff", label: "Staff" },
];

var SECTION_GROUPS: { [id: string]: string } = {
  dashboard: "start",
  wallet: "money",
  markets: "money",
  treasury: "money",
  printing: "money",
  services: "money",
  assets: "money",
  bounties: "contribute",
  evidence: "contribute",
  "ai-subsidy": "contribute",
  governance: "contribute",
  archive: "learn",
  "build-lab": "learn",
  atlas: "learn",
  profile: "you",
  notifications: "you",
  analytics: "you",
  settings: "you",
  admin: "staff",
};

var sections: SectionDefinition[] = [];
var activeSection: SectionDefinition | null = null;
var viewObserversAttached = false;
var shellBound = false;
var guideEntries: GuideEntry[] = [];
var guideIndexRequested = false;

function simpleMode(): boolean {
  var value = document.documentElement.getAttribute("data-simple");
  return value === "on";
}

function groupFor(section: SectionDefinition): string {
  return section.group || SECTION_GROUPS[section.id] || "you";
}

export function registerSection(section: SectionDefinition): void {
  sections.push(section);
}

function findSection(id: string): SectionDefinition | null {
  var index: number;
  for (index = 0; index < sections.length; index += 1) {
    var section = sections[index];
    if (section && section.id === id) {
      return section;
    }
  }
  return null;
}

function canAccess(section: SectionDefinition): boolean {
  if (section.feature && !featureEnabled(section.feature)) {
    return false;
  }
  if (!section.roles || section.roles.length === 0) {
    return true;
  }
  return hasAnyRole(section.roles);
}

function accessibleSections(): SectionDefinition[] {
  var result: SectionDefinition[] = [];
  var index: number;
  for (index = 0; index < sections.length; index += 1) {
    var section = sections[index];
    if (section && canAccess(section)) {
      result.push(section);
    }
  }
  return result;
}

function navItem(section: SectionDefinition): HTMLElement {
  var item = el("div", "nav-item");
  var link = linkEl("#" + section.id, section.label);
  link.setAttribute("data-section", section.id);
  if (section.description) {
    link.setAttribute("title", section.description);
  }
  item.appendChild(link);
  var hint = textEl("span", section.description ? section.description : "", "nav-hint");
  hint.setAttribute("aria-hidden", "true");
  item.appendChild(hint);
  return item;
}

function renderGroup(group: NavGroup, definitions: SectionDefinition[]): HTMLElement {
  var block = el("div", "nav-group");
  block.setAttribute("data-nav-group", group.id);
  block.setAttribute("role", "group");
  block.setAttribute("aria-label", group.label);
  var title = textEl("span", group.label, "nav-group-title");
  block.appendChild(title);
  var items = el("div", "nav-group-items");
  var index: number;
  for (index = 0; index < definitions.length; index += 1) {
    var section = definitions[index];
    if (section) {
      items.appendChild(navItem(section));
    }
  }
  block.appendChild(items);
  return block;
}

function renderNavigation(): void {
  var nav = document.getElementById("nav-links");
  if (!nav) {
    return;
  }
  clearChildren(nav);
  var available = accessibleSections();
  var simple = simpleMode();
  var index: number;
  var groupIndex: number;
  if (simple) {
    var primary = el("div", "nav-group nav-group-primary");
    primary.setAttribute("data-nav-group", "primary");
    primary.setAttribute("role", "group");
    primary.setAttribute("aria-label", "Start");
    var primaryTitle = textEl("span", "Start here", "nav-group-title");
    primary.appendChild(primaryTitle);
    var items = el("div", "nav-group-items");
    var primaryIds = ["dashboard", "wallet", "bounties", "markets"];
    for (index = 0; index < available.length; index += 1) {
      var candidate = available[index];
      if (
        candidate &&
        (candidate.simplePrimary || primaryIds.indexOf(candidate.id) >= 0)
      ) {
        items.appendChild(navItem(candidate));
      }
    }
    var help = el("div", "nav-item nav-item-help");
    var helpLink = linkEl("/guide/", "Help and guides");
    helpLink.setAttribute("target", "_blank");
    helpLink.setAttribute("rel", "noopener");
    help.appendChild(helpLink);
    var helpHint = textEl("span", "Step-by-step help for every screen", "nav-hint");
    helpHint.setAttribute("aria-hidden", "true");
    help.appendChild(helpHint);
    items.appendChild(help);
    primary.appendChild(items);
    nav.appendChild(primary);

    var more = document.createElement("details");
    more.className = "nav-all";
    var summary = document.createElement("summary");
    summary.textContent = "All sections";
    more.appendChild(summary);
    var moreBody = el("div", "nav-all-groups");
    for (groupIndex = 0; groupIndex < GROUPS.length; groupIndex += 1) {
      var group = GROUPS[groupIndex];
      if (!group) {
        continue;
      }
      var groupSections: SectionDefinition[] = [];
      for (index = 0; index < available.length; index += 1) {
        var section = available[index];
        if (
          section &&
          groupFor(section) === group.id &&
          primaryIds.indexOf(section.id) < 0 &&
          !section.simplePrimary
        ) {
          groupSections.push(section);
        }
      }
      if (groupSections.length > 0) {
        moreBody.appendChild(renderGroup(group, groupSections));
      }
    }
    more.appendChild(moreBody);
    nav.appendChild(more);
    return;
  }

  for (groupIndex = 0; groupIndex < GROUPS.length; groupIndex += 1) {
    var navGroup = GROUPS[groupIndex];
    if (!navGroup) {
      continue;
    }
    var members: SectionDefinition[] = [];
    for (index = 0; index < available.length; index += 1) {
      var entry = available[index];
      if (entry && groupFor(entry) === navGroup.id) {
        members.push(entry);
      }
    }
    if (members.length > 0) {
      nav.appendChild(renderGroup(navGroup, members));
    }
  }
}

function setActiveLink(id: string): void {
  var nav = document.getElementById("nav-links");
  if (!nav) {
    return;
  }
  var links = nav.querySelectorAll("a[data-section]");
  var index: number;
  for (index = 0; index < links.length; index += 1) {
    var link = links[index] as HTMLAnchorElement | null;
    if (!link) {
      continue;
    }
    if (link.getAttribute("data-section") === id) {
      link.className = "active";
      link.setAttribute("aria-current", "page");
    } else {
      link.className = "";
      link.removeAttribute("aria-current");
    }
  }
}

function closeMobileMenu(): void {
  var nav = document.getElementById("nav-links");
  var toggle = document.getElementById("menu-toggle");
  if (!nav || !toggle) {
    return;
  }
  nav.className = "nav-links";
  toggle.setAttribute("aria-expanded", "false");
  toggle.textContent = "Menu";
}

function toggleMobileMenu(): void {
  var nav = document.getElementById("nav-links");
  var toggle = document.getElementById("menu-toggle");
  if (!nav || !toggle) {
    return;
  }
  var open = nav.className.indexOf("open") < 0;
  nav.className = open ? "nav-links open" : "nav-links";
  toggle.setAttribute("aria-expanded", open ? "true" : "false");
  toggle.textContent = open ? "Close menu" : "Menu";
}

function pageHelpHref(section: SectionDefinition): string {
  if (section.guide) {
    return section.guide;
  }
  if (section.id === "admin") {
    return "/guide/admin/index.html";
  }
  return "/guide/" + section.id + ".html";
}

function updateHelpBar(section: SectionDefinition): void {
  var bar = document.getElementById("app-help-bar");
  if (!bar) {
    return;
  }
  clearChildren(bar);
  var text = el("span", "page-help-title");
  text.textContent = "Need help with " + section.label + "?";
  bar.appendChild(text);
  var link = linkEl(pageHelpHref(section), "Open the guide");
  link.className = "page-help-link";
  link.setAttribute("target", "_blank");
  link.setAttribute("rel", "noopener");
  link.setAttribute("data-guide-link", section.id);
  bar.appendChild(link);
  bar.removeAttribute("hidden");
}

function loadSection(section: SectionDefinition, focusView?: boolean): void {
  var view = document.getElementById("app-view");
  if (!view) {
    return;
  }
  if (activeSection && activeSection.leave) {
    activeSection.leave();
  }
  clearChildren(view);
  activeSection = section;
  setActiveLink(section.id);
  closeMobileMenu();
  document.title = section.label + " - DCMS";
  window.scrollTo(0, 0);
  updateHelpBar(section);
  section.load(view);
  setActionSection(section.id, view);
  if (focusView) {
    view.focus();
  }
}

function route(focusView?: boolean): void {
  var view = document.getElementById("app-view");
  if (!view) {
    return;
  }
  var hash = window.location.hash;
  var target = hash.charAt(0) === "#" ? hash.substring(1) : "";
  if (target === "app-view") {
    view.focus();
    return;
  }
  var section: SectionDefinition | null = null;

  if (!target) {
    section = findSection("dashboard");
  } else {
    section = findSection(target);
  }

  if (!section || !canAccess(section)) {
    if (window.location.hash === "#dashboard") {
      section = findSection("dashboard");
    }
    if (!section || !canAccess(section)) {
      window.location.hash = "#dashboard";
      return;
    }
  }

  loadSection(section, focusView);
}

function markEdited(event: Event): void {
  var target = event.target as DirtyElement | null;
  if (!target || !target.tagName) {
    return;
  }
  var tag = target.tagName.toUpperCase();
  if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") {
    target.__dcmsDirty = true;
  }
}

function hasPendingEdits(view: HTMLElement): boolean {
  var controls = view.querySelectorAll("input, textarea, select");
  var index: number;
  for (index = 0; index < controls.length; index += 1) {
    var control = controls[index] as DirtyElement | null;
    if (control && control.__dcmsDirty === true) {
      return true;
    }
  }
  return false;
}

function hasActiveControl(): boolean {
  var focused = document.activeElement as HTMLElement | null;
  if (!focused || !focused.tagName) {
    return false;
  }
  if (focused.isContentEditable === true) {
    return true;
  }
  var tag = focused.tagName.toUpperCase();
  return tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT";
}

function hasActiveSelection(view: HTMLElement): boolean {
  if (!window.getSelection) {
    return false;
  }
  var selection = window.getSelection();
  if (!selection || selection.rangeCount === 0 || selection.isCollapsed) {
    return false;
  }
  var anchor = selection.anchorNode;
  return !!(anchor && view.contains(anchor));
}

function captureOpenDetails(view: HTMLElement): boolean[] {
  var details = view.querySelectorAll("details");
  var state: boolean[] = [];
  var index: number;
  for (index = 0; index < details.length; index += 1) {
    var item = details[index] as HTMLDetailsElement | null;
    state.push(!!(item && item.open));
  }
  return state;
}

function restoreOpenDetails(view: HTMLElement, state: boolean[]): void {
  var details = view.querySelectorAll("details");
  var index: number;
  for (index = 0; index < details.length && index < state.length; index += 1) {
    var item = details[index] as HTMLDetailsElement | null;
    if (item && state[index]) {
      item.open = true;
    }
  }
}

function restoreScroll(
  view: HTMLElement,
  section: SectionDefinition,
  x: number,
  y: number,
): void {
  var attempts = 0;
  function apply(): void {
    if (activeSection !== section || document.getElementById("app-view") !== view) {
      return;
    }
    window.scrollTo(x, y);
    attempts += 1;
    var top = window.pageYOffset || document.documentElement.scrollTop || 0;
    if (attempts < 4 && top < y) {
      window.setTimeout(apply, 150);
    }
  }
  apply();
}

export function refreshActiveSection(): void {
  var view = document.getElementById("app-view");
  if (!view || !activeSection) {
    return;
  }
  if (hasActiveControl() || hasPendingEdits(view) || hasActiveSelection(view)) {
    return;
  }
  var section = activeSection;
  var scrollX = window.pageXOffset || document.documentElement.scrollLeft || 0;
  var scrollY = window.pageYOffset || document.documentElement.scrollTop || 0;
  var openDetails = captureOpenDetails(view);
  if (section.leave) {
    section.leave();
  }
  clearChildren(view);
  updateHelpBar(section);
  section.load(view);
  setActionSection(section.id, view);
  restoreOpenDetails(view, openDetails);
  restoreScroll(view, section, scrollX, scrollY);
}

function loadGuideIndex(): void {
  if (guideIndexRequested) {
    return;
  }
  guideIndexRequested = true;
  var xhr = new XMLHttpRequest();
  xhr.open("GET", "/guide/search-index.json", true);
  xhr.setRequestHeader("Accept", "application/json");
  xhr.onload = function () {
    if (xhr.status < 200 || xhr.status >= 300 || !xhr.responseText) {
      return;
    }
    try {
      var parsed: unknown = JSON.parse(xhr.responseText);
      var raw: unknown[] = [];
      if (Array.isArray(parsed)) {
        raw = parsed;
      } else if (isRecord(parsed) && Array.isArray(parsed["entries"])) {
        raw = parsed["entries"];
      }
      var index: number;
      for (index = 0; index < raw.length; index += 1) {
        var item = raw[index];
        if (!isRecord(item)) {
          continue;
        }
        var url = readString(item, "url");
        if (url.indexOf("/guide/") !== 0) {
          continue;
        }
        guideEntries.push({
          title: readString(item, "title"),
          url: url,
          summary: readString(item, "summary"),
          section: readString(item, "section"),
        });
      }
    } catch (error) {
      void error;
    }
  };
  xhr.onerror = function () {
    // Search still works for app sections if the guide has not been built.
  };
  xhr.send(null);
}

function resultLink(href: string, title: string, hint: string, external: boolean): HTMLElement {
  var item = el("div", "find-result");
  var link = linkEl(href, title);
  if (external) {
    link.setAttribute("target", "_blank");
    link.setAttribute("rel", "noopener");
    link.className = "find-guide-link";
  }
  item.appendChild(link);
  if (hint) {
    var hintNode = textEl("span", hint, "find-hint");
    item.appendChild(hintNode);
  }
  return item;
}

function renderFindResults(query: string): void {
  var results = document.getElementById("find-results");
  var input = document.getElementById("find-input") as HTMLInputElement | null;
  if (!results) {
    return;
  }
  clearChildren(results);
  var needle = query.replace(/^\s+|\s+$/g, "").toLowerCase();
  var available = accessibleSections();
  var matchCount = 0;
  var index: number;
  for (index = 0; index < available.length; index += 1) {
    var section = available[index];
    if (!section) {
      continue;
    }
    var text = (
      section.label +
      " " +
      (section.description ? section.description : "") +
      " " +
      (section.keywords ? section.keywords : "") +
      " " +
      section.id
    ).toLowerCase();
    if (needle && text.indexOf(needle) < 0) {
      continue;
    }
    results.appendChild(
      resultLink(
        "#" + section.id,
        section.label,
        section.description ? section.description : "Open this section",
        false,
      ),
    );
    matchCount += 1;
  }
  if (needle) {
    for (index = 0; index < guideEntries.length; index += 1) {
      var entry = guideEntries[index];
      if (!entry) {
        continue;
      }
      var guideText = (
        entry.title +
        " " +
        (entry.summary ? entry.summary : "") +
        " " +
        (entry.section ? entry.section : "")
      ).toLowerCase();
      if (guideText.indexOf(needle) < 0) {
        continue;
      }
      results.appendChild(
        resultLink(
          entry.url,
          entry.title + " (guide)",
          (entry.summary ? entry.summary + " " : "") + "Opens in a new tab.",
          true,
        ),
      );
      matchCount += 1;
    }
  }
  if (matchCount === 0) {
    results.appendChild(
      paragraph("No matching section or guide page. Try a simpler word such as wallet, bounty, or password.", "muted"),
    );
  }
  if (!needle && input) {
    input.setAttribute("aria-describedby", "find-hint");
    var hint = document.getElementById("find-hint");
    if (hint) {
      hint.textContent = "Type what you want to do. Matching screens open in the app; guide pages open in a new tab.";
    }
  }
}

function bindFind(): void {
  const toggle = document.getElementById("find-toggle");
  const panel = document.getElementById("find-panel");
  const input = document.getElementById("find-input") as HTMLInputElement | null;
  const close = document.getElementById("find-close");
  if (!toggle || !panel || !input) {
    return;
  }
  const toggleEl: HTMLElement = toggle;
  const panelEl: HTMLElement = panel;
  const inputEl: HTMLInputElement = input;

  function closePanel(): void {
    panelEl.setAttribute("hidden", "hidden");
    toggleEl.setAttribute("aria-expanded", "false");
    toggleEl.focus();
  }

  function openPanel(): void {
    panelEl.removeAttribute("hidden");
    toggleEl.setAttribute("aria-expanded", "true");
    loadGuideIndex();
    renderFindResults("");
    inputEl.value = "";
    inputEl.focus();
  }

  toggleEl.addEventListener("click", function () {
    if (panelEl.hasAttribute("hidden")) {
      openPanel();
    } else {
      closePanel();
    }
  });
  if (close) {
    close.addEventListener("click", closePanel);
  }
  inputEl.addEventListener("input", function () {
    renderFindResults(input.value);
  });
  panelEl.addEventListener("keydown", function (event) {
    var key = event.key || "";
    if (key === "Escape" || event.keyCode === 27) {
      event.preventDefault();
      closePanel();
    }
  });
  panelEl.addEventListener("click", function (event) {
    var target = event.target as HTMLElement | null;
    if (!target || !target.closest) {
      return;
    }
    var link = target.closest("a");
    if (link) {
      var href = link.getAttribute("href") || "";
      if (href.charAt(0) === "#") {
        panel.setAttribute("hidden", "hidden");
        toggle.setAttribute("aria-expanded", "false");
      }
    }
  });
  document.addEventListener("keydown", function (event) {
    var target = event.target as HTMLElement | null;
    if (
      !target ||
      !target.tagName ||
      target.tagName.toUpperCase() !== "INPUT" ||
      target.getAttribute("type") === "checkbox" ||
      target.getAttribute("type") === "radio"
    ) {
      if ((event.key === "/" || event.key === "?") && panel.hasAttribute("hidden")) {
        var active = document.activeElement as HTMLElement | null;
        var tag = active && active.tagName ? active.tagName.toUpperCase() : "";
        if (tag !== "INPUT" && tag !== "TEXTAREA" && tag !== "SELECT") {
          event.preventDefault();
          openPanel();
        }
      }
    }
  });
}

function bindSimpleModeChanges(): void {
  document.addEventListener("dcms:simplechange", function () {
    renderNavigation();
    if (activeSection) {
      setActiveLink(activeSection.id);
    }
  });
}

export function startNavigation(): void {
  renderNavigation();
  var view = document.getElementById("app-view");
  if (view && !viewObserversAttached) {
    view.addEventListener("input", markEdited, false);
    view.addEventListener("change", markEdited, false);
    observeActions(view, function () {
      return activeSection ? activeSection.id : "";
    });
    viewObserversAttached = true;
  }
  if (!shellBound) {
    shellBound = true;
    var menuToggle = document.getElementById("menu-toggle");
    if (menuToggle) {
      menuToggle.addEventListener("click", toggleMobileMenu);
    }
    bindFind();
    bindSimpleModeChanges();
  }
  var skipLink = document.querySelector(".skip-link") as HTMLAnchorElement | null;
  if (skipLink) {
    skipLink.addEventListener("click", function (event) {
      var target = document.getElementById("app-view");
      if (!target) {
        return;
      }
      event.preventDefault();
      target.focus();
    });
  }
  window.addEventListener("hashchange", function () {
    route(true);
  });
  if (!window.location.hash) {
    route();
    return;
  }
  route();
}
