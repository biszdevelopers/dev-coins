import { get, post, withQuery } from "../core/api-client";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  heading,
  paragraph,
  setNotice,
  showError,
  showLoading,
} from "../core/dom";
import { countLabel, formatUtc, humanize, toNumber } from "../core/format";
import { isRecord, readString } from "../core/json";

interface NotificationItem {
  id: string;
  kind: string;
  title: string;
  body: string;
  read_at: string | null;
  created_at: string;
}

function asNumber(value: unknown): number {
  return typeof value === "number" || typeof value === "string"
    ? toNumber(value)
    : 0;
}

function parseItems(data: unknown): NotificationItem[] {
  var items: NotificationItem[] = [];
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
    var read = raw["read_at"];
    items.push({
      id: readString(raw, "id"),
      kind: readString(raw, "kind"),
      title: readString(raw, "title"),
      body: readString(raw, "body"),
      read_at: typeof read === "string" ? read : null,
      created_at: readString(raw, "created_at"),
    });
  }
  return items;
}

export function renderNotifications(container: HTMLElement): void {
  container.appendChild(heading("Notifications", 1));
  container.appendChild(
    paragraph(
      "Account, contribution, market, and Archive updates.",
      "muted",
    ),
  );
  container.appendChild(
    paragraph(
      "Unread notifications are highlighted. Mark read clears one notification; Mark all read clears every unread notification.",
      "muted small",
    ),
  );
  var feedback = alertBox();
  container.appendChild(feedback);
  var toolbar = el("div", "toolbar");
  var unreadOnly = buttonEl("Unread only", "button");
  unreadOnly.className = "small";
  unreadOnly.setAttribute("aria-pressed", "false");
  unreadOnly.setAttribute("title", "Show only unread notifications");
  var all = buttonEl("All", "button");
  all.className = "small";
  all.setAttribute("aria-pressed", "true");
  all.setAttribute("title", "Show all notifications");
  var markAll = buttonEl("Mark all read", "button");
  markAll.className = "small";
  markAll.setAttribute("title", "Mark every unread notification as read");
  toolbar.appendChild(unreadOnly);
  toolbar.appendChild(all);
  toolbar.appendChild(markAll);
  container.appendChild(toolbar);
  var body = el("div");
  container.appendChild(body);
  var showUnread = false;

  function load(): void {
    showLoading(body, "Loading notifications...");
    get<unknown>(
      withQuery("/notifications", [
        ["unread", showUnread ? 1 : ""],
        ["limit", 50],
        ["offset", 0],
      ]),
      function (error, data) {
        if (error) {
          setNotice(feedback, error.message, "error");
          showError(
            body,
            "Could not load notifications.",
            function () {
              setNotice(feedback, "", "error");
              load();
            },
            "/guide/notifications.html",
          );
          return;
        }
        var items = parseItems(data);
        clearChildren(body);
        var unread = isRecord(data) ? asNumber(data["unread"]) : 0;
        body.appendChild(
          paragraph(
            "Showing " + items.length + " notifications. " + unread + " unread.",
            "muted small",
          ),
        );
        if (items.length === 0) {
          body.appendChild(paragraph("Nothing needs attention.", "muted"));
          return;
        }
        var index: number;
        for (index = 0; index < items.length; index += 1) {
          var item = items[index];
          if (!item) {
            continue;
          }
          var row = el(
            "div",
            "notification-row" + (item.read_at ? "" : " unread"),
          );
          var head = el("div", "notification-head");
          head.appendChild(el("strong", "")).textContent = item.title;
          var meta = el("span", "muted small");
          meta.textContent =
            humanize(item.kind) + " on " + formatUtc(item.created_at);
          head.appendChild(meta);
          row.appendChild(head);
          if (item.body) {
            row.appendChild(paragraph(item.body, "notification-body"));
          }
          if (!item.read_at) {
            var read = buttonEl("Mark read", "button");
            read.className = "small";
            (function (id: string) {
              read.addEventListener("click", function () {
                read.disabled = true;
                post<unknown>(
                  "/notifications/" + encodeURIComponent(id) + "/read",
                  {},
                  function (error) {
                    if (error) {
                      setNotice(feedback, error.message, "error");
                      read.disabled = false;
                      return;
                    }
                    load();
                  },
                );
              });
            })(item.id);
            row.appendChild(read);
          }
          body.appendChild(row);
        }
      },
    );
  }

  unreadOnly.addEventListener("click", function () {
    showUnread = true;
    unreadOnly.setAttribute("aria-pressed", "true");
    all.setAttribute("aria-pressed", "false");
    load();
  });
  all.addEventListener("click", function () {
    showUnread = false;
    unreadOnly.setAttribute("aria-pressed", "false");
    all.setAttribute("aria-pressed", "true");
    load();
  });
  markAll.addEventListener("click", function () {
    markAll.disabled = true;
    post<unknown>("/notifications/read-all", {}, function (error, data) {
      markAll.disabled = false;
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var marked = isRecord(data) ? asNumber(data["marked"]) : 0;
      setNotice(
        feedback,
        countLabel(marked, "notification", "notifications") + " marked read.",
        "success",
      );
      load();
    });
  });

  load();
}
