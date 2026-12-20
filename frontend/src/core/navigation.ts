import { featureEnabled, hasAnyRole } from "./application";
import { clearChildren, linkEl } from "./dom";

interface DirtyElement extends HTMLElement {
  __dcmsDirty?: boolean;
}

export interface SectionDefinition {
  id: string;
  label: string;
  feature?: string;
  roles?: string[];
  load: (container: HTMLElement) => void;
  leave?: () => void;
}

var sections: SectionDefinition[] = [];
var activeSection: SectionDefinition | null = null;
var viewObserversAttached = false;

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

function renderNavigation(): void {
  var nav = document.getElementById("nav-links");
  if (!nav) {
    return;
  }
  clearChildren(nav);
  var index: number;
  for (index = 0; index < sections.length; index += 1) {
    var section = sections[index];
    if (!section || !canAccess(section)) {
      continue;
    }
    var link = linkEl("#" + section.id, section.label);
    link.setAttribute("data-section", section.id);
    nav.appendChild(link);
  }
}

function setActiveLink(id: string): void {
  var nav = document.getElementById("nav-links");
  if (!nav) {
    return;
  }
  var index: number;
  for (index = 0; index < nav.childNodes.length; index += 1) {
    var child = nav.childNodes[index];
    if (!child || child.nodeType !== 1) {
      continue;
    }
    var link = child as HTMLAnchorElement;
    if (link.getAttribute("data-section") === id) {
      link.className = "active";
      link.setAttribute("aria-current", "page");
    } else {
      link.className = "";
      link.removeAttribute("aria-current");
    }
  }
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
  document.title = section.label + " - DCMS";
  window.scrollTo(0, 0);
  section.load(view);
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
  if (section.leave) {
    section.leave();
  }
  clearChildren(view);
  section.load(view);
  restoreScroll(view, section, scrollX, scrollY);
}

export function startNavigation(): void {
  renderNavigation();
  var view = document.getElementById("app-view");
  if (view && !viewObserversAttached) {
    view.addEventListener("input", markEdited, false);
    view.addEventListener("change", markEdited, false);
    viewObserversAttached = true;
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
