import { generateIdempotencyKey, get, post, request } from "../core/api-client";
import { getSession, hasRole } from "../core/application";
import { confirmAction } from "../core/dialogs";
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
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatInteger, formatUtc, humanize, toNumber } from "../core/format";
import { isRecord, readString } from "../core/json";
import { renderTabs } from "../core/tabs";

interface Scenario {
  code: string;
  title: string;
  mode: string;
  difficulty: string;
  description: string;
  reward_xp: number;
  content_version: number;
}

interface Card {
  code: string;
  name: string;
  cost: number;
  description: string;
}

interface SessionMeta {
  id: string;
  title: string;
  status: string;
  mode: string;
  turn_number: number;
  score: number;
  host_member_id: string;
  created_at: string;
}

interface Player {
  member_id: string;
  username: string;
  seat: number;
  status: string;
  ready: boolean;
}

interface Defect {
  id: string;
  component: string;
  kind: string;
  name: string;
  critical: boolean;
  fixed: boolean;
  verified: boolean;
}

interface Objective {
  id: string;
  text: string;
  type: string;
  points: number;
  required: boolean;
  met: boolean;
}

interface GameState {
  turn: number;
  max_turns: number;
  action_points: number;
  stability: number;
  technical_debt: number;
  test_coverage: number;
  compute: number;
  memory: number;
  insight: number;
  backups: number;
  components: Array<{ id: string; name: string; stability: number; critical: boolean }>;
  defects: Defect[];
  hidden_defects: number;
  objectives: Objective[];
  hand: string[];
  deck_count: number;
  discard_count: number;
  log: string[];
  players: string[];
  completed: boolean;
  failed: boolean;
  score: number;
}

interface SessionResponse {
  session: SessionMeta;
  state: GameState;
  players: Player[];
  turn_member_id: string;
}

interface Deck {
  id: string;
  name: string;
  cards: string[];
}

function asNumber(value: unknown): number {
  return typeof value === "number" || typeof value === "string"
    ? toNumber(value)
    : 0;
}

function parseScenarios(data: unknown): Scenario[] {
  var items: Scenario[] = [];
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
      code: readString(raw, "code"),
      title: readString(raw, "title"),
      mode: readString(raw, "mode"),
      difficulty: readString(raw, "difficulty"),
      description: readString(raw, "description"),
      reward_xp: asNumber(raw["reward_xp"]),
      content_version: asNumber(raw["content_version"]),
    });
  }
  return items;
}

function parseCards(data: unknown): Card[] {
  var items: Card[] = [];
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
      code: readString(raw, "code"),
      name: readString(raw, "name"),
      cost: asNumber(raw["cost"]),
      description: readString(raw, "description"),
    });
  }
  return items;
}

function parseSessions(data: unknown): SessionMeta[] {
  var items: SessionMeta[] = [];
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
      id: readString(raw, "id"),
      title: readString(raw, "title"),
      status: readString(raw, "status"),
      mode: readString(raw, "mode"),
      turn_number: asNumber(raw["turn_number"]),
      score: asNumber(raw["score"]),
      host_member_id: readString(raw, "host_member_id"),
      created_at: readString(raw, "created_at"),
    });
  }
  return items;
}

function parseDecks(data: unknown): Deck[] {
  var items: Deck[] = [];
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
    var cards: string[] = [];
    try {
      var parsed = JSON.parse(readString(raw, "cards")) as unknown;
      if (Array.isArray(parsed)) {
        for (var cardIndex = 0; cardIndex < parsed.length; cardIndex += 1) {
          var card = parsed[cardIndex];
          if (typeof card === "string") {
            cards.push(card);
          }
        }
      }
    } catch {
      cards = [];
    }
    items.push({
      id: readString(raw, "id"),
      name: readString(raw, "name"),
      cards: cards,
    });
  }
  return items;
}

function parseState(raw: unknown): GameState | null {
  if (!isRecord(raw)) {
    return null;
  }
  var components: Array<{ id: string; name: string; stability: number; critical: boolean }> = [];
  if (Array.isArray(raw["components"])) {
    (raw["components"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        components.push({
          id: readString(item, "id"),
          name: readString(item, "name"),
          stability: asNumber(item["stability"]),
          critical: item["critical"] === true,
        });
      }
    });
  }
  var defects: Defect[] = [];
  if (Array.isArray(raw["defects"])) {
    (raw["defects"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        defects.push({
          id: readString(item, "id"),
          component: readString(item, "component"),
          kind: readString(item, "kind"),
          name: readString(item, "name"),
          critical: item["critical"] === true,
          fixed: item["fixed"] === true,
          verified: item["verified"] === true,
        });
      }
    });
  }
  var objectives: Objective[] = [];
  if (Array.isArray(raw["objectives"])) {
    (raw["objectives"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        objectives.push({
          id: readString(item, "id"),
          text: readString(item, "text"),
          type: readString(item, "type"),
          points: asNumber(item["points"]),
          required: item["required"] === true,
          met: item["met"] === true,
        });
      }
    });
  }
  var hand: string[] = [];
  if (Array.isArray(raw["hand"])) {
    (raw["hand"] as unknown[]).forEach(function (item) {
      if (typeof item === "string") {
        hand.push(item);
      }
    });
  }
  var log: string[] = [];
  if (Array.isArray(raw["log"])) {
    (raw["log"] as unknown[]).forEach(function (item) {
      if (typeof item === "string") {
        log.push(item);
      }
    });
  }
  return {
    turn: asNumber(raw["turn"]),
    max_turns: asNumber(raw["max_turns"]),
    action_points: asNumber(raw["action_points"]),
    stability: asNumber(raw["stability"]),
    technical_debt: asNumber(raw["technical_debt"]),
    test_coverage: asNumber(raw["test_coverage"]),
    compute: asNumber(raw["compute"]),
    memory: asNumber(raw["memory"]),
    insight: asNumber(raw["insight"]),
    backups: asNumber(raw["backups"]),
    components: components,
    defects: defects,
    hidden_defects: asNumber(raw["hidden_defects"]),
    objectives: objectives,
    hand: hand,
    deck_count: asNumber(raw["deck_count"]),
    discard_count: asNumber(raw["discard_count"]),
    log: log,
    players: [],
    completed: raw["completed"] === true,
    failed: raw["failed"] === true,
    score: asNumber(raw["score"]),
  };
}

function parseSession(raw: unknown): SessionResponse | null {
  if (!isRecord(raw) || !isRecord(raw["session"])) {
    return null;
  }
  var sessionRaw = raw["session"];
  var meta: SessionMeta = {
    id: readString(sessionRaw, "id"),
    title: readString(sessionRaw, "title"),
    status: readString(sessionRaw, "status"),
    mode: readString(sessionRaw, "mode"),
    turn_number: asNumber(sessionRaw["turn_number"]),
    score: asNumber(sessionRaw["score"]),
    host_member_id: readString(sessionRaw, "host_member_id"),
    created_at: readString(sessionRaw, "created_at"),
  };
  var players: Player[] = [];
  if (Array.isArray(raw["players"])) {
    (raw["players"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        players.push({
          member_id: readString(item, "member_id"),
          username: readString(item, "username"),
          seat: asNumber(item["seat"]),
          status: readString(item, "status"),
          ready: item["ready"] === true,
        });
      }
    });
  }
  var state = parseState(raw["state"]);
  if (!state) {
    return null;
  }
  state.players = players.map(function (item) {
    return item.member_id;
  });
  return {
    session: meta,
    state: state,
    players: players,
    turn_member_id:
      typeof raw["turn_member_id"] === "string"
        ? (raw["turn_member_id"] as string)
        : "",
  };
}

function currentMemberId(): string {
  var session = getSession();
  return session && session.member.id ? session.member.id : "";
}

var activeSessionId = "";

export function renderBuildLab(container: HTMLElement): void {
  var feedback = alertBox();
  var body = el("div");
  var tabBar = el("div", "tab-bar");
  tabBar.setAttribute("role", "tablist");
  var cardLibrary: Card[] = [];
  var decks: Deck[] = [];

  container.appendChild(heading("Build Lab", 1));
  container.appendChild(
    paragraph(
      "Practice fixing software in short, turn-based scenarios. You spend action points to investigate components, patch defects, and verify the fix. Your deck decides which cards you can draw. Solo, co-op (team), duel (competitive), and sandbox sessions all use the same rules, so the same actions give the same result.",
      "muted",
    ),
  );
  container.appendChild(feedback);
  container.appendChild(tabBar);
  container.appendChild(body);

  function setTab(name: string): void {
    activeSessionId = "";
    var names: Array<{ id: string; label: string }> = [
      { id: "scenarios", label: "Scenarios" },
      { id: "sessions", label: "My sessions" },
      { id: "deck", label: "Deck builder" },
    ];
    if (hasRole("ADMIN")) {
      names.push({ id: "author", label: "Author" });
    }
    renderTabs(tabBar, body, "buildlab", names, name, setTab);
    if (name === "scenarios") {
      loadScenarios();
    } else if (name === "deck") {
      renderDeckBuilder();
    } else if (name === "author") {
      renderAuthoring();
    } else {
      loadSessions();
    }
  }

  function renderAuthoring(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Scenario authoring", 2));
    panel.appendChild(
      paragraph(
        "Scenario authoring is for administrators. A scenario definition is checked with the same rules used when content is loaded. Save draft stores your changes as a new version and unpublishes the scenario until you publish it. Publish makes the saved version available to members. Preview sandbox starts a test session from the saved version and never pays XP.",
        "muted small",
      ),
    );
    var listBody = el("div");
    var formNotice = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var code = inputEl("code", "text");
    var title = inputEl("title", "text");
    var mode = selectEl(
      "mode",
      [
        { value: "INCIDENT", label: "Incident" },
        { value: "ARCHITECTURE", label: "Architecture" },
        { value: "ALGORITHM", label: "Algorithm" },
        { value: "RESEARCH", label: "Research" },
        { value: "SYSTEMS", label: "Systems" },
        { value: "RELEASE", label: "Release" },
        { value: "COOPERATIVE", label: "Cooperative" },
        { value: "COMPETITIVE", label: "Competitive" },
        { value: "SANDBOX", label: "Sandbox" },
        { value: "TUTORIAL", label: "Tutorial" },
      ],
      false,
    );
    var difficulty = selectEl(
      "difficulty",
      [
        { value: "INTRO", label: "Intro" },
        { value: "STANDARD", label: "Standard" },
        { value: "ADVANCED", label: "Advanced" },
        { value: "EXPERT", label: "Expert" },
      ],
      false,
    );
    var reward = inputEl("reward_xp", "number", "30");
    var definition = textAreaEl("definition", 16);
    definition.setAttribute("spellcheck", "false");
    var save = buttonEl("Save draft", "submit", "button-primary");
    var publish = buttonEl("Publish", "button");
    var preview = buttonEl("Preview sandbox", "button");
    var reset = buttonEl("New scenario", "button");

    form.appendChild(formField("Code", code, "Lowercase slug, 3-80 characters."));
    form.appendChild(formField("Title", title));
    form.appendChild(formField("Mode", mode));
    form.appendChild(formField("Difficulty", difficulty));
    form.appendChild(formField("Reward XP", reward, "First completion only."));
    form.appendChild(
      formField(
        "Definition JSON",
        definition,
        "Scenario definition in JSON. It is checked with the same validation rules as the content loader.",
      ),
    );
    form.appendChild(save);
    form.appendChild(publish);
    form.appendChild(preview);
    form.appendChild(reset);
    panel.appendChild(listBody);
    panel.appendChild(formNotice);
    panel.appendChild(form);
    body.appendChild(panel);

    var editingCode = "";

    function fill(item: unknown): void {
      if (!isRecord(item)) {
        return;
      }
      editingCode = readString(item, "code");
      code.value = editingCode;
      code.disabled = true;
      title.value = readString(item, "title");
      mode.value = readString(item, "mode");
      difficulty.value = readString(item, "difficulty");
      reward.value = String(item["reward_xp"] || 0);
      definition.value = JSON.stringify(item["definition"] || {}, null, 2);
      setNotice(
        formNotice,
        "Editing " + editingCode + ", version " + String(item["content_version"] || 1) + ". Saving creates a new version.",
        "info",
      );
    }

    function resetForm(): void {
      editingCode = "";
      code.disabled = false;
      form.reset();
      reward.value = "30";
      setNotice(formNotice, "", "error");
    }

    function loadAuthoring(): void {
      showLoading(listBody, "Loading scenarios...");
      get<unknown>("/build-lab/admin/scenarios", function (error, data) {
        if (error) {
          showError(
            listBody,
            "Could not load authoring content. " + error.message,
            loadAuthoring,
            "/guide/build-lab.html",
          );
          return;
        }
        clearChildren(listBody);
        var items = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
        var rows: Array<Array<string | HTMLElement>> = [];
        var index: number;
        for (index = 0; index < items.length; index += 1) {
          var item = items[index];
          if (!isRecord(item)) {
            continue;
          }
          var selectButton = buttonEl("Edit", "button");
          selectButton.setAttribute("data-author-code", readString(item, "code"));
          selectButton.addEventListener("click", function (event) {
            var target = event.currentTarget as HTMLButtonElement;
            var targetCode = target.getAttribute("data-author-code");
            var found: unknown = null;
            var itemIndex: number;
            for (itemIndex = 0; itemIndex < items.length; itemIndex += 1) {
              if (readString(items[itemIndex], "code") === targetCode) {
                found = items[itemIndex];
                break;
              }
            }
            fill(found);
          });
          rows.push([
            readString(item, "code"),
            readString(item, "title"),
            humanize(readString(item, "mode")),
            humanize(readString(item, "difficulty")),
            String(item["content_version"] || 1),
            item["published"] === true ? "Published" : "Draft",
            selectButton,
          ]);
        }
        listBody.appendChild(
          wrapTable(
            tableEl(
              ["Code", "Title", "Mode", "Difficulty", "Version", "State", "Action"],
              rows,
            ),
          ),
        );
      });
    }

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(formNotice, "", "error");
      var codeText = code.value.trim();
      var titleText = title.value.trim();
      if (!codeText || !/^[a-z0-9][a-z0-9-]{2,79}$/.test(codeText)) {
        setNotice(formNotice, "Enter a lowercase scenario code.", "error");
        code.focus();
        return;
      }
      if (!titleText) {
        setNotice(formNotice, "Enter a title.", "error");
        title.focus();
        return;
      }
      var parsedDefinition: unknown;
      try {
        parsedDefinition = JSON.parse(definition.value);
      } catch (error) {
        void error;
        setNotice(formNotice, "The definition is not valid JSON.", "error");
        definition.focus();
        return;
      }
      var rewardValue = parseInt(reward.value, 10);
      if (isNaN(rewardValue) || rewardValue < 0 || rewardValue > 1000) {
        setNotice(formNotice, "Enter a reward between 0 and 1000 XP.", "error");
        reward.focus();
        return;
      }
      var payload: { [key: string]: unknown } = {
        code: codeText,
        title: titleText,
        mode: mode.value,
        difficulty: difficulty.value,
        reward_xp: rewardValue,
        definition: parsedDefinition,
      };
      save.disabled = true;
      var method = editingCode ? "PUT" : "POST";
      var path = editingCode
        ? "/build-lab/admin/scenarios/" + encodeURIComponent(editingCode)
        : "/build-lab/admin/scenarios";
      request<unknown>(method, path, payload, function (error) {
        save.disabled = false;
        if (error) {
          setNotice(formNotice, error.message, "error");
          return;
        }
        setNotice(
          formNotice,
          editingCode ? "New draft version saved." : "Scenario draft created.",
          "success",
        );
        if (!editingCode) {
          editingCode = codeText;
          code.disabled = true;
        }
        loadAuthoring();
      });
    });

    publish.addEventListener("click", function () {
      if (!editingCode) {
        setNotice(formNotice, "Save the scenario before publishing.", "error");
        return;
      }
      publish.disabled = true;
      post<unknown>(
        "/build-lab/admin/scenarios/" + encodeURIComponent(editingCode) + "/publish",
        {},
        function (error) {
          publish.disabled = false;
          if (error) {
            setNotice(formNotice, error.message, "error");
            return;
          }
          setNotice(formNotice, "Scenario published.", "success");
          loadAuthoring();
        },
      );
    });

    preview.addEventListener("click", function () {
      if (!editingCode) {
        setNotice(formNotice, "Save the scenario before previewing.", "error");
        return;
      }
      preview.disabled = true;
      post<unknown>(
        "/build-lab/sessions",
        {
          scenario_code: editingCode,
          mode: "SANDBOX",
          preview: true,
        },
        function (error, data) {
          preview.disabled = false;
          if (error) {
            setNotice(formNotice, error.message, "error");
            return;
          }
          var response = parseSession(data);
          if (!response) {
            setNotice(formNotice, "The preview response was invalid.", "error");
            return;
          }
          renderSession(response);
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    reset.addEventListener("click", function (event) {
      event.preventDefault();
      resetForm();
    });

    loadAuthoring();
  }

  function openSession(id: string): void {
    activeSessionId = id;
    clearChildren(body);
    showLoading(body, "Loading session...");
    get<unknown>("/build-lab/sessions/" + encodeURIComponent(id), function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load this session. " + error.message,
          function () {
            openSession(id);
          },
          "/guide/build-lab.html",
        );
        return;
      }
      var response = parseSession(data);
      if (!response) {
        showError(
          body,
          "The session details could not be read. Try loading the session again.",
          function () {
            openSession(id);
          },
          "/guide/build-lab.html",
        );
        return;
      }
      renderSession(response);
    });
  }

  function startScenario(code: string, mode: string, trigger?: HTMLButtonElement): void {
    if (trigger) {
      trigger.disabled = true;
    }
    var deckSelect = document.getElementById("build-lab-deck") as HTMLSelectElement | null;
    var deckId = deckSelect && deckSelect.value ? deckSelect.value : undefined;
    var payload: { [key: string]: string } = { scenario_code: code, mode: mode };
    if (deckId) {
      payload["deck_id"] = deckId;
    }
    post<unknown>(
      "/build-lab/sessions",
      payload,
      function (error, data) {
        if (error) {
          if (trigger) {
            trigger.disabled = false;
          }
          setNotice(feedback, error.message, "error");
          return;
        }
        var response = parseSession(data);
        if (!response) {
          if (trigger) {
            trigger.disabled = false;
          }
          setNotice(feedback, "The session response was invalid.", "error");
          return;
        }
        setNotice(feedback, "", "error");
        activeSessionId = response.session.id;
        renderSession(response);
      },
      { idempotencyKey: generateIdempotencyKey() },
    );
  }

  function renderScenarioTable(scenarios: Scenario[]): void {
    body.appendChild(
      paragraph(
        "Choose a deck, pick a scenario, then choose how to play. Solo plays alone, Co-op opens a team lobby, Duel is competitive, and Sandbox never awards XP. Co-op and Duel wait for the host to start once everyone has joined.",
        "muted small",
      ),
    );
    var deckSelect = selectEl("deck_id", [{ value: "", label: "Starter deck" }]);
    deckSelect.id = "build-lab-deck";
    decks.forEach(function (deck) {
      var option = document.createElement("option");
      option.value = deck.id;
      option.textContent = deck.name;
      deckSelect.appendChild(option);
    });
    body.appendChild(
      formField(
        "Deck",
        deckSelect,
        "The deck you draw from during the session. The starter deck is used if you do not choose one.",
      ),
    );
    var rows: Array<Array<Node | string>> = [];
    scenarios.forEach(function (scenario) {
      var actions = el("div", "table-actions");
      var solo = buttonEl("Solo", "button", "button-primary");
      solo.addEventListener("click", function () {
        startScenario(scenario.code, "SOLO", solo);
      });
      var coop = buttonEl("Co-op", "button");
      coop.addEventListener("click", function () {
        startScenario(scenario.code, "COOPERATIVE", coop);
      });
      var competitive = buttonEl("Duel", "button");
      competitive.addEventListener("click", function () {
        startScenario(scenario.code, "COMPETITIVE", competitive);
      });
      actions.appendChild(solo);
      actions.appendChild(coop);
      actions.appendChild(competitive);
      rows.push([
        scenario.title,
        humanize(scenario.mode),
        humanize(scenario.difficulty),
        formatInteger(scenario.reward_xp) + " XP",
        actions,
      ]);
    });
    body.appendChild(
      wrapTable(
        tableEl(
          ["Scenario", "Mode", "Difficulty", "Reward", "Start"],
          rows,
        ),
      ),
    );
    body.appendChild(
      paragraph(
        "Co-op and duel sessions open a lobby first. Share the session id and the host starts the session after everyone joins. Sandbox sessions never award XP.",
        "muted small",
      ),
    );
  }

  function loadScenarios(): void {
    showLoading(body, "Loading scenarios...");
    get<unknown>("/build-lab/decks", function (deckError, deckData) {
      if (!deckError) {
        decks = parseDecks(deckData);
      }
      get<unknown>("/build-lab/scenarios", function (error, data) {
        if (error) {
          showError(
            body,
            "Could not load scenarios. " + error.message,
            loadScenarios,
            "/guide/build-lab.html",
          );
          return;
        }
        var scenarios = parseScenarios(data);
        clearChildren(body);
        body.appendChild(
          paragraph(
            scenarios.length === 0
              ? "No scenarios are published yet. If you are an administrator, add or publish one in the Author tab."
              : scenarios.length + " scenarios are available. Pick a deck, a scenario, and how to play.",
            "muted small",
          ),
        );
        renderScenarioTable(scenarios);
      });
    });
  }

  function loadSessions(): void {
    clearChildren(body);
    showLoading(body, "Loading sessions...");
    get<unknown>("/build-lab/sessions", function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load your sessions. " + error.message,
          loadSessions,
          "/guide/build-lab.html",
        );
        return;
      }
      var sessions = parseSessions(data);
      clearChildren(body);
      body.appendChild(heading("My sessions", 2));
      body.appendChild(
        paragraph(
          "Open a session to play, resume, or review it. Completed sessions also offer a replay. Sessions you host can be started from their lobby.",
          "muted small",
        ),
      );
      if (sessions.length === 0) {
        body.appendChild(
          paragraph(
            "No sessions yet. Start a scenario from the Scenarios tab, or join one using a session id below.",
            "muted",
          ),
        );
      } else {
        var rows: Array<Array<Node | string>> = [];
        sessions.forEach(function (session) {
          var open = buttonEl("Open", "button");
          open.addEventListener("click", function () {
            openSession(session.id);
          });
          rows.push([
            session.title,
            humanize(session.mode),
            humanize(session.status),
            formatInteger(session.turn_number),
            formatInteger(session.score),
            formatUtc(session.created_at),
            open,
          ]);
        });
        body.appendChild(
          wrapTable(
            tableEl(
              ["Scenario", "Mode", "Status", "Turn", "Score", "Created", "Open"],
              rows,
            ),
          ),
        );
      }
      var joinPanel = el("div", "panel");
      joinPanel.appendChild(heading("Join a session", 2));
      joinPanel.appendChild(
        paragraph(
          "Ask the host for the session id. Joining opens the lobby; the host starts the session when everyone is ready.",
          "muted small",
        ),
      );
      var joinInput = inputEl("session_id", "text");
      joinPanel.appendChild(formField("Session id", joinInput));
      var join = buttonEl("Join", "button", "button-primary");
      joinPanel.appendChild(join);
      join.addEventListener("click", function () {
        var id = joinInput.value.trim();
        if (!id) {
          setNotice(feedback, "Enter a session id.", "error");
          return;
        }
        join.disabled = true;
        post<unknown>("/build-lab/sessions/" + encodeURIComponent(id) + "/join", {}, function (joinError) {
          join.disabled = false;
          if (joinError) {
            setNotice(feedback, joinError.message, "error");
            return;
          }
          setNotice(feedback, "Joined the lobby.", "success");
          openSession(id);
        });
      });
      body.appendChild(joinPanel);
    });
  }

  function renderDeckBuilder(): void {
    clearChildren(body);
    var panel = el("div", "panel");
    panel.appendChild(heading("Deck builder", 2));
    panel.appendChild(
      paragraph(
        "A deck is the set of cards you can draw during a scenario. Choose exactly 12 functional cards. All abilities are free; your deck changes which tools you can draw. Save the deck here, then pick it on the Scenarios tab before starting a session.",
        "muted small",
      ),
    );
    var nameInput = inputEl("name", "text");
    panel.appendChild(formField("Deck name", nameInput));
    var list = el("div", "deck-list");
    var selected: { [key: string]: boolean } = {};
    cardLibrary.forEach(function (card) {
      var row = document.createElement("label");
      row.className = "checkbox-row";
      var checkbox = document.createElement("input");
      checkbox.type = "checkbox";
      checkbox.value = card.code;
      row.appendChild(checkbox);
      row.appendChild(
        document.createTextNode(
          card.name + " (" + card.cost + " AP) - " + card.description,
        ),
      );
      checkbox.addEventListener("change", function () {
        selected[card.code] = checkbox.checked;
        updateCount();
      });
      list.appendChild(row);
    });
    panel.appendChild(list);
    var count = paragraph("0 of 12 cards selected.", "muted small");
    panel.appendChild(count);
    var save = buttonEl("Save deck", "button", "button-primary");
    panel.appendChild(save);
    var status = alertBox();
    panel.appendChild(status);

    function updateCount(): void {
      var total = 0;
      Object.keys(selected).forEach(function (key) {
        if (selected[key]) {
          total += 1;
        }
      });
      count.textContent = total + " of 12 cards selected.";
      save.disabled = total !== 12;
    }

    updateCount();
    save.addEventListener("click", function () {
      var cards = Object.keys(selected).filter(function (key) {
        return selected[key];
      });
      save.disabled = true;
      post<unknown>(
        "/build-lab/decks",
        { name: nameInput.value.trim() || "My deck", cards: cards },
        function (error) {
          save.disabled = false;
          if (error) {
            setNotice(status, error.message, "error");
            return;
          }
          setNotice(status, "Deck saved.", "success");
          get<unknown>("/build-lab/decks", function (deckError, deckData) {
            if (!deckError) {
              decks = parseDecks(deckData);
            }
          });
        },
      );
    });

    body.appendChild(panel);
  }

  function renderSession(response: SessionResponse): void {
    var state = response.state;
    var session = response.session;
    clearChildren(body);

    var header = el("div", "panel");
    var titleRow = el("div", "card-detail-head");
    titleRow.appendChild(heading(session.title, 2));
    var back = buttonEl("Back", "button");
    back.addEventListener("click", function () {
      activeSessionId = "";
      loadSessions();
    });
    titleRow.appendChild(back);
    header.appendChild(titleRow);
    header.appendChild(
      paragraph(
        humanize(session.mode) + " - " + humanize(session.status) +
          " - turn " + formatInteger(state.turn) + " of " +
          formatInteger(state.max_turns),
        "muted small",
      ),
    );
    var players = response.players.map(function (item) {
      return item.username;
    });
    header.appendChild(paragraph("Players: " + (players.join(", ") || "none"), "small"));
    body.appendChild(header);

    var isHost = !!session.host_member_id && session.host_member_id === currentMemberId();
    if (isHost && (session.status === "LOBBY" || session.status === "ACTIVE")) {
      var abandon = buttonEl("Abandon session", "button", "button-danger");
      abandon.addEventListener("click", function () {
        confirmAction(
          {
            title: "Abandon this session?",
            message:
              "Abandoning ends the session for every player and cannot be undone. The session remains in the list as abandoned but can no longer be played.",
            details: [session.title],
            confirmLabel: "Abandon session",
            cancelLabel: "Keep session",
            tone: "danger",
          },
          function () {
            abandon.disabled = true;
            post<unknown>(
              "/build-lab/sessions/" + encodeURIComponent(session.id) + "/abandon",
              {},
              function (error) {
                abandon.disabled = false;
                if (error) {
                  setNotice(feedback, error.message, "error");
                  return;
                }
                setNotice(feedback, "Session abandoned.", "success");
                openSession(session.id);
              },
            );
          },
        );
      });
      body.appendChild(abandon);
    }

    if (session.status === "ABANDONED") {
      var abandonedPanel = el("div", "panel");
      abandonedPanel.appendChild(heading("Session abandoned", 2));
      abandonedPanel.appendChild(
        paragraph("This session was abandoned by its host and can no longer be played.", "muted"),
      );
      body.appendChild(abandonedPanel);
      return;
    }

    if (session.status === "LOBBY") {
      var lobby = el("div", "panel");
      lobby.appendChild(heading("Lobby", 2));
      lobby.appendChild(
        paragraph(
          "Share this session id with the other players. When everyone has joined, the host starts the session and turn 1 begins: " +
            session.id,
          "small",
        ),
      );
      if (isHost) {
        var start = buttonEl("Start session", "button", "button-primary");
        start.addEventListener("click", function () {
          start.disabled = true;
          post<unknown>("/build-lab/sessions/" + encodeURIComponent(session.id) + "/start", {}, function (error) {
            start.disabled = false;
            if (error) {
              setNotice(feedback, error.message, "error");
              return;
            }
            openSession(session.id);
          });
        });
        lobby.appendChild(start);
      } else {
        lobby.appendChild(
          paragraph("Only the host can start this session. Waiting for the host.", "muted"),
        );
      }
      body.appendChild(lobby);
      return;
    }

    var resources = el("div", "panel");
    resources.appendChild(heading("Resources", 2));
    var resourceRows: string[][] = [
      ["Stability", formatInteger(state.stability)],
      ["Action points", formatInteger(state.action_points)],
      ["Technical debt", formatInteger(state.technical_debt)],
      ["Test coverage", formatInteger(state.test_coverage)],
      ["Compute", formatInteger(state.compute)],
      ["Memory", formatInteger(state.memory)],
      ["Insight", formatInteger(state.insight)],
      ["Backups", formatInteger(state.backups)],
      ["Score", formatInteger(state.score)],
      ["Deck", formatInteger(state.deck_count) + " cards"],
      ["Discard", formatInteger(state.discard_count) + " cards"],
      ["Hidden defects", formatInteger(state.hidden_defects)],
    ];
    resources.appendChild(wrapTable(tableEl(["Resource", "Value"], resourceRows)));
    body.appendChild(resources);

    var components = el("div", "panel");
    components.appendChild(heading("Components", 2));
    var componentRows: string[][] = [];
    state.components.forEach(function (component) {
      componentRows.push([
        component.name,
        formatInteger(component.stability),
        component.critical ? "Critical" : "Supporting",
      ]);
    });
    components.appendChild(
      wrapTable(tableEl(["Component", "Stability", "Role"], componentRows)),
    );
    body.appendChild(components);

    var objectivePanel = el("div", "panel");
    objectivePanel.appendChild(heading("Objectives", 2));
    var objectiveRows: string[][] = [];
    state.objectives.forEach(function (objective) {
      objectiveRows.push([
        objective.text,
        objective.required ? "Required" : "Optional",
        formatInteger(objective.points) + " points",
        objective.met ? "Met" : "Not met",
      ]);
    });
    objectivePanel.appendChild(
      wrapTable(
        tableEl(["Objective", "Importance", "Points", "Status"], objectiveRows),
      ),
    );
    body.appendChild(objectivePanel);

    var defectPanel = el("div", "panel");
    defectPanel.appendChild(heading("Discovered defects", 2));
    if (state.defects.length === 0) {
      defectPanel.appendChild(paragraph("No defects discovered yet.", "muted"));
    } else {
      var defectRows: string[][] = [];
      state.defects.forEach(function (defect) {
        defectRows.push([
          defect.name,
          defect.component,
          humanize(defect.kind),
          defect.critical ? "Critical" : "Supporting",
          defect.fixed ? "Fixed" : "Open",
          defect.verified ? "Verified" : "Unverified",
        ]);
      });
      defectPanel.appendChild(
        wrapTable(
          tableEl(
            ["Defect", "Component", "Kind", "Role", "Fix", "Verification"],
            defectRows,
          ),
        ),
      );
    }
    body.appendChild(defectPanel);

    if (session.status === "COMPLETED" || session.status === "FAILED") {
      var result = el("div", "panel");
      result.appendChild(heading("Result", 2));
      result.appendChild(
        paragraph(
          session.status === "COMPLETED"
            ? "Scenario completed with " + formatInteger(state.score) + " points."
            : "Scenario failed on turn " + formatInteger(state.turn) + " with " + formatInteger(state.score) + " points.",
          "balance",
        ),
      );
      result.appendChild(
        paragraph("Show replay lists every action taken, turn by turn, after the session ended.", "muted small"),
      );
      var replay = buttonEl("Show replay", "button");
      result.appendChild(replay);
      var replayBody = el("div");
      result.appendChild(replayBody);
      var loadReplay = function (): void {
        showLoading(replayBody, "Loading replay...");
        get<unknown>("/build-lab/sessions/" + encodeURIComponent(session.id) + "/replay", function (error, data) {
          if (error) {
            showError(
              replayBody,
              "Could not load the replay. " + error.message,
              loadReplay,
              "/guide/build-lab.html",
            );
            return;
          }
          var actions: string[][] = [];
          if (isRecord(data) && Array.isArray(data["actions"])) {
            (data["actions"] as unknown[]).forEach(function (item) {
              if (isRecord(item)) {
                actions.push([
                  formatInteger(asNumber(item["turn"])),
                  readString(item, "actor"),
                  humanize(readString(item, "action")),
                  readString(item, "card_code") || "\u2014",
                  readString(item, "target_id") || "\u2014",
                ]);
              }
            });
          }
          clearChildren(replayBody);
          replayBody.appendChild(
            wrapTable(
              tableEl(["Turn", "Actor", "Action", "Card", "Target"], actions),
            ),
          );
        });
      };
      replay.addEventListener("click", loadReplay);
      body.appendChild(result);
      return;
    }

    var playPanel = el("div", "panel");
    playPanel.appendChild(heading("Your hand", 2));
    playPanel.appendChild(
      paragraph(
        "On your turn, choose a target, play one card from your hand, then end the turn. Patch and regression cards need a defect target; investigation can target a component. Some defects stay hidden until you investigate.",
        "muted small",
      ),
    );
    if (response.turn_member_id !== currentMemberId()) {
      playPanel.appendChild(
        paragraph("It is another player's turn. Waiting for them to act.", "muted"),
      );
    }
    var targetSelect = selectEl("target", [{ value: "", label: "No target" }]);
    state.defects.forEach(function (defect) {
      var option = document.createElement("option");
      option.value = defect.id;
      option.textContent = defect.name;
      targetSelect.appendChild(option);
    });
    state.components.forEach(function (component) {
      var option = document.createElement("option");
      option.value = component.id;
      option.textContent = "Component: " + component.name;
      targetSelect.appendChild(option);
    });
    playPanel.appendChild(
      formField(
        "Target",
        targetSelect,
        "Patch and regression need a defect. Investigation can target a component. End turn finishes your turn.",
      ),
    );
    var hand = el("div", "toolbar");
    state.hand.forEach(function (code) {
      var card: Card | null = null;
      var cardIndex: number;
      for (cardIndex = 0; cardIndex < cardLibrary.length; cardIndex += 1) {
        var entry = cardLibrary[cardIndex];
        if (entry && entry.code === code) {
          card = entry;
          break;
        }
      }
      var button = buttonEl(
        (card ? card.name : code) + (card ? " (" + card.cost + " AP)" : ""),
        "button",
        "pull-button",
      );
      button.title = card ? card.description : "";
      button.disabled = response.turn_member_id !== currentMemberId();
      button.addEventListener("click", function () {
        button.disabled = true;
        post<unknown>(
          "/build-lab/sessions/" + encodeURIComponent(session.id) + "/actions",
          { card_code: code, target_id: targetSelect.value },
          function (error) {
            button.disabled = false;
            if (error) {
              setNotice(feedback, error.message, "error");
              return;
            }
            openSession(session.id);
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      hand.appendChild(button);
    });
    if (state.hand.length === 0) {
      hand.appendChild(paragraph("No cards in hand.", "muted"));
    }
    playPanel.appendChild(hand);
    var endTurn = buttonEl("End turn", "button", "button-primary");
    endTurn.addEventListener("click", function () {
      endTurn.disabled = true;
      post<unknown>(
        "/build-lab/sessions/" + encodeURIComponent(session.id) + "/end-turn",
        {},
        function (error) {
          if (error) {
            setNotice(feedback, error.message, "error");
            endTurn.disabled = false;
            return;
          }
          openSession(session.id);
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
    playPanel.appendChild(endTurn);
    body.appendChild(playPanel);

    var logPanel = el("div", "panel");
    logPanel.appendChild(heading("Log", 2));
    var list = document.createElement("ol");
    state.log.forEach(function (line) {
      var item = document.createElement("li");
      item.textContent = line;
      list.appendChild(item);
    });
    logPanel.appendChild(list);
    body.appendChild(logPanel);
  }

  get<unknown>("/build-lab/cards", function (error, data) {
    if (!error) {
      cardLibrary = parseCards(data);
    }
    if (activeSessionId) {
      openSession(activeSessionId);
    } else {
      setTab("scenarios");
    }
  });
}
