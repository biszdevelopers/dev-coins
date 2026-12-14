import { featureEnabled, hasAnyRole } from "./application";
import { clearChildren, linkEl } from "./dom";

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

function loadSection(section: SectionDefinition): void {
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
}

function route(): void {
  var view = document.getElementById("app-view");
  if (!view) {
    return;
  }
  var hash = window.location.hash;
  var target = hash.charAt(0) === "#" ? hash.substring(1) : "";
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

  loadSection(section);
}

export function refreshActiveSection(): void {
  var view = document.getElementById("app-view");
  if (!view || !activeSection) {
    return;
  }
  var focused = document.activeElement;
  if (focused && focused.tagName) {
    var tag = focused.tagName.toUpperCase();
    if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") {
      return;
    }
  }
  if (activeSection.leave) {
    activeSection.leave();
  }
  clearChildren(view);
  activeSection.load(view);
}

export function startNavigation(): void {
  renderNavigation();
  window.addEventListener("hashchange", route);
  if (!window.location.hash) {
    route();
    return;
  }
  route();
}
