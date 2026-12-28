import { get, post, put } from "../core/api-client";
import { getSession, hasRole } from "../core/application";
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
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatUtc, humanize } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";

interface TrackView {
  code: string;
  name: string;
  description: string;
  stage: number | null;
  stage_name: string | null;
  criteria: string | null;
  awarded_at: string | null;
}

function tracksFrom(payload: unknown): TrackView[] {
  var items = isRecord(payload) && Array.isArray(payload["mastery"]) ? payload["mastery"] : [];
  var tracks: TrackView[] = [];
  var index: number;
  for (index = 0; index < items.length; index += 1) {
    var item = items[index];
    if (!isRecord(item)) {
      continue;
    }
    tracks.push({
      code: readString(item, "code"),
      name: readString(item, "name"),
      description: readString(item, "description"),
      stage: typeof item["stage"] === "number" ? (item["stage"] as number) : null,
      stage_name: typeof item["stage_name"] === "string" ? item["stage_name"] : null,
      criteria: typeof item["criteria"] === "string" ? item["criteria"] : null,
      awarded_at: typeof item["awarded_at"] === "string" ? item["awarded_at"] : null,
    });
  }
  return tracks;
}

export function renderProfile(container: HTMLElement): void {
  container.appendChild(heading("Profile", 1));
  container.appendChild(
    paragraph(
      "Your profile is private until you publish it to the organization. Balances, grades, AI expenditure, sanctions, and restricted evidence are never included.",
      "muted",
    ),
  );
  container.appendChild(
    paragraph(
      "Edit your details and mastery selection below, look up another member's published profile, or see the verified contribution leaderboard.",
      "muted small",
    ),
  );

  var ownNotice = alertBox();
  var ownBody = el("div");
  var awardBody = el("div");
  container.appendChild(ownNotice);
  container.appendChild(ownBody);
  container.appendChild(awardBody);

  var tracks: TrackView[] = [];

  function refreshAwardForm(): void {
    if (!hasRole("ADMIN")) {
      clearChildren(awardBody);
      return;
    }
    clearChildren(awardBody);
    renderMasteryAward(awardBody, tracks, loadOwn);
  }

  function loadOwn(keepNotice?: boolean): void {
    showLoading(ownBody, "Loading your profile...");
    get<unknown>("/profiles/me", function (error, data) {
      if (error) {
        showError(ownBody, "Could not load your profile.", loadOwn, "/guide/profile.html");
        setNotice(ownNotice, error.message, "error");
        return;
      }
      tracks = tracksFrom(data);
      if (!keepNotice) {
        setNotice(ownNotice, "", "error");
      }
      buildOwn(data);
      refreshAwardForm();
    });
  }

  function buildOwn(data: unknown): void {
    clearChildren(ownBody);
    if (!isRecord(data)) {
      ownBody.appendChild(paragraph("Profile data is unavailable.", "muted"));
      return;
    }
    var panel = el("div", "panel");
    panel.appendChild(heading("Your details", 2));
    panel.appendChild(
      paragraph(
        "These details appear on your profile when it is visible to organization members. Choose what to include with the visibility and show options below.",
        "muted small",
      ),
    );

    if (typeof data["avatar_evidence_id"] === "string") {
      var picture = document.createElement("img");
      picture.src =
        "/api/v1/evidence/" +
        encodeURIComponent(data["avatar_evidence_id"] as string) +
        "/download?inline=1";
      picture.alt = "Your profile picture";
      picture.className = "profile-picture";
      panel.appendChild(picture);
    }

    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var biography = textAreaEl(
      "biography",
      4,
      typeof data["biography"] === "string" ? data["biography"] : "",
    );
    var avatar = selectEl("avatar_evidence_id", [{ value: "", label: "No picture" }], false);
    var favorite = selectEl("favorite_card_code", [{ value: "", label: "No favorite card" }], false);
    var favoriteCollection = isRecord(data["collection"]) ? data["collection"] : null;
    var initialFavorite = favoriteCollection
      ? readString(favoriteCollection, "favorite_card")
      : readString(data, "favorite_card_code");
    var favoriteName = favoriteCollection
      ? readString(favoriteCollection, "favorite_card_name")
      : "";
    var favoriteChanged = false;
    favorite.addEventListener("change", function () {
      favoriteChanged = true;
    });
    var visibility = selectEl(
      "profile_visibility",
      [
        { value: "PRIVATE", label: "Private" },
        { value: "MEMBERS", label: "Visible to organization members" },
      ],
      false,
    );
    visibility.value = readString(data, "profile_visibility") || "PRIVATE";
    var showContributions = inputEl("show_contributions", "checkbox");
    showContributions.checked = data["show_contributions"] === true;
    var showCollection = inputEl("show_collection", "checkbox");
    showCollection.checked = data["show_collection"] === true;
    var showAchievements = inputEl("show_achievements", "checkbox");
    showAchievements.checked = data["show_achievements"] === true;
    var selected = selectEl(
      "selected_mastery_tracks",
      tracks.map(function (track) {
        return { value: track.code, label: track.name };
      }),
      true,
    );
    var selectedCodes = Array.isArray(data["selected_mastery_tracks"])
      ? (data["selected_mastery_tracks"] as unknown[])
      : [];
    var optionIndex: number;
    for (optionIndex = 0; optionIndex < selected.options.length; optionIndex += 1) {
      var selectedOption = selected.options[optionIndex];
      if (!selectedOption) {
        continue;
      }
      if (selectedCodes.indexOf(selectedOption.value) >= 0) {
        selectedOption.selected = true;
      }
    }
    form.appendChild(
      formField("Biography", biography, "A short introduction shown on your published profile."),
    );
    form.appendChild(
      formField("Profile picture", avatar, "Only a verified, organization-visible image can be selected."),
    );
    form.appendChild(
      formField("Favorite card", favorite, "Optional. Shown on your published profile."),
    );
    form.appendChild(
      formField(
        "Visibility",
        visibility,
        "Private keeps your profile hidden. Visible to organization members publishes it to member lookup and the leaderboard.",
      ),
    );
    form.appendChild(
      formField(
        "Show accepted contributions",
        showContributions,
        "Include accepted contributions in your published profile.",
      ),
    );
    form.appendChild(
      formField("Show collection", showCollection, "Include your Archive collection summary."),
    );
    form.appendChild(
      formField("Show achievements", showAchievements, "Include achievements you have earned."),
    );
    form.appendChild(
      formField(
        "Selected mastery tracks",
        selected,
        "Hold Ctrl or Command to select more than one. If you select any tracks, the mastery table below shows only those tracks.",
      ),
    );
    var save = buttonEl("Save profile", "submit", "button-primary");
    form.appendChild(save);
    panel.appendChild(form);
    ownBody.appendChild(panel);

    get<unknown>("/evidence?limit=200", function (evidenceError, evidence) {
      if (evidenceError) {
        return;
      }
      var currentAvatar = readString(data, "avatar_evidence_id");
      var evidenceItems = readItems(evidence);
      var session = getSession();
      var username = session && session.member ? session.member.username : "";
      var index: number;
      for (index = 0; index < evidenceItems.length; index += 1) {
        var item = evidenceItems[index];
        if (!isRecord(item)) {
          continue;
        }
        if (
          readString(item, "uploader_username") === username &&
          readString(item, "status") === "VERIFIED" &&
          readString(item, "content_type").indexOf("image/") === 0
        ) {
          var evidenceOption = document.createElement("option");
          evidenceOption.value = readString(item, "id");
          evidenceOption.textContent = readString(item, "filename");
          avatar.appendChild(evidenceOption);
        }
      }
      avatar.value = currentAvatar;
    });

    get<unknown>("/archive/cards?limit=200", function (cardError, catalog) {
      if (cardError) {
        return;
      }
      var cards = readItems(catalog);
      var hasFavoriteOption = false;
      var index: number;
      for (index = 0; index < cards.length; index += 1) {
        var card = cards[index];
        if (!isRecord(card)) {
          continue;
        }
        var cardOption = document.createElement("option");
        var code = readString(card, "code") || readString(card, "id");
        cardOption.value = code;
        cardOption.textContent = readString(card, "name") || code;
        if (initialFavorite && code === initialFavorite) {
          hasFavoriteOption = true;
        }
        favorite.appendChild(cardOption);
      }
      if (initialFavorite && !hasFavoriteOption) {
        var currentOption = document.createElement("option");
        currentOption.value = initialFavorite;
        currentOption.textContent = favoriteName || initialFavorite;
        favorite.appendChild(currentOption);
      }
      favorite.value = initialFavorite;
    });

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var chosen: string[] = [];
      var index: number;
      for (index = 0; index < selected.options.length; index += 1) {
        var chosenOption = selected.options[index];
        if (chosenOption && chosenOption.selected) {
          chosen.push(chosenOption.value);
        }
      }
      save.disabled = true;
      var profileBody: { [key: string]: unknown } = {
        biography: biography.value.trim(),
        avatar_evidence_id: avatar.value,
        profile_visibility: visibility.value,
        show_contributions: showContributions.checked,
        show_collection: showCollection.checked,
        show_achievements: showAchievements.checked,
        selected_mastery_tracks: chosen,
      };
      if (favoriteChanged) {
        profileBody["favorite_card_code"] = favorite.value;
      }
      put<unknown>(
        "/profiles/me",
        profileBody,
        function (saveError) {
          save.disabled = false;
          if (saveError) {
            setNotice(ownNotice, saveError.message, "error");
            return;
          }
          setNotice(ownNotice, "Profile saved.", "success");
          loadOwn(true);
        },
      );
    });

    var masteryPanel = el("div", "panel");
    masteryPanel.appendChild(heading("Your mastery", 2));
    masteryPanel.appendChild(
      paragraph(
        "A mastery stage is awarded by an administrator after reviewing evidence. It is a verified credential, not a purchase. Select mastery tracks above to filter this table.",
        "muted small",
      ),
    );
    var rows: Array<Array<string | HTMLElement>> = [];
    var trackIndex: number;
    for (trackIndex = 0; trackIndex < tracks.length; trackIndex += 1) {
      var track = tracks[trackIndex];
      if (!track) {
        continue;
      }
      if (
        selectedCodes.length > 0 &&
        selectedCodes.indexOf(track.code) < 0
      ) {
        continue;
      }
      rows.push([
        track.name,
        track.stage ? track.stage_name || humanize(String(track.stage)) : "Not awarded",
        track.criteria || "",
        track.awarded_at ? formatUtc(track.awarded_at) : "",
      ]);
    }
    masteryPanel.appendChild(
      wrapTable(tableEl(["Track", "Stage", "Criteria", "Awarded"], rows)),
    );
    ownBody.appendChild(masteryPanel);
  }

  loadOwn();
  renderLookup(container);
  renderLeaderboard(container);
}

function renderMasteryAward(
  container: HTMLElement,
  tracks: TrackView[],
  reload: () => void,
): void {
  var panel = el("div", "panel");
  panel.appendChild(heading("Award mastery", 2));
  panel.appendChild(
    paragraph(
      "Record a stage with a written evidence note. The member is notified and the award is audited.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  var member = selectEl("member_id", [{ value: "", label: "Loading members..." }], false);
  var track = selectEl(
    "track_code",
    tracks.map(function (item) {
      return { value: item.code, label: item.name };
    }),
    false,
  );
  var stage = selectEl(
    "stage",
    [
      { value: "1", label: "1 - Explorer" },
      { value: "2", label: "2 - Practitioner" },
      { value: "3", label: "3 - Specialist" },
      { value: "4", label: "4 - Expert" },
      { value: "5", label: "5 - Fellow" },
    ],
    false,
  );
  var evidence = textAreaEl("evidence", 3);
  var submit = buttonEl("Award stage", "submit", "button-primary");
  form.appendChild(formField("Member", member));
  form.appendChild(formField("Track", track, "The skill track for this award."));
  form.appendChild(formField("Stage", stage, "Stages rise from 1 - Explorer to 5 - Fellow."));
  form.appendChild(
    formField("Evidence", evidence, "At least 20 characters describing the evidence."),
  );
  form.appendChild(submit);
  panel.appendChild(notice);
  panel.appendChild(form);
  container.appendChild(panel);

  get<unknown>("/admin/members", function (error, data) {
    if (error) {
      setNotice(notice, error.message, "error");
      return;
    }
    var members = readItems(data);
    clearChildren(member);
    var placeholder = document.createElement("option");
    placeholder.value = "";
    placeholder.textContent = "Select a member";
    member.appendChild(placeholder);
    var index: number;
    for (index = 0; index < members.length; index += 1) {
      var item = members[index];
      if (!isRecord(item) || readString(item, "status") === "SYSTEM") {
        continue;
      }
      var option = document.createElement("option");
      option.value = readString(item, "id");
      option.textContent =
        readString(item, "display_name") + " (" + readString(item, "username") + ")";
      member.appendChild(option);
    }
  });

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!member.value) {
      setNotice(notice, "Select a member.", "error");
      return;
    }
    if (evidence.value.trim().length < 20) {
      setNotice(notice, "Enter at least 20 characters of evidence.", "error");
      return;
    }
    submit.disabled = true;
    post<unknown>(
      "/profiles/mastery",
      {
        member_id: member.value,
        track_code: track.value,
        stage: parseInt(stage.value, 10),
        evidence: evidence.value.trim(),
      },
      function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Mastery stage recorded.", "success");
        form.reset();
        reload();
      },
    );
  });
}

function renderLookup(container: HTMLElement): void {
  var panel = el("div", "panel");
  panel.appendChild(heading("Member profiles", 2));
  panel.appendChild(
    paragraph(
      "Enter a member's username to view their published profile. Private profiles show only a short notice.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  var username = inputEl("username", "text");
  var submit = buttonEl("View profile", "submit");
  form.appendChild(formField("Username", username, "The member's exact username."));
  form.appendChild(submit);
  var body = el("div");
  panel.appendChild(notice);
  panel.appendChild(form);
  panel.appendChild(body);
  container.appendChild(panel);

  function loadMember(): void {
    var name = username.value.trim();
    if (!name) {
      setNotice(notice, "Enter a username.", "error");
      username.focus();
      return;
    }
    submit.disabled = true;
    showLoading(body, "Loading profile...");
    get<unknown>("/profiles/member/" + encodeURIComponent(name), function (error, data) {
      submit.disabled = false;
      if (error) {
        setNotice(notice, error.message, "error");
        showError(body, "Could not load the profile.", loadMember, "/guide/profile.html");
        return;
      }
      setNotice(notice, "", "error");
      renderPublicProfile(body, data);
    });
  }

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    loadMember();
  });
}

function renderPublicProfile(container: HTMLElement, data: unknown): void {
  clearChildren(container);
  if (!isRecord(data)) {
    container.appendChild(paragraph("Profile data is unavailable.", "muted"));
    return;
  }
  var panel = el("div");
  panel.appendChild(heading(readString(data, "display_name"), 3));
  if (data["private"] === true) {
    panel.appendChild(
      paragraph("This member has not published a profile to the organization.", "muted"),
    );
    container.appendChild(panel);
    return;
  }
  panel.appendChild(
    paragraph(
      "@" + readString(data, "username") + " - verified level " +
        String(data["verified_level"] || 1) + " (" +
        String(data["verified_xp"] || 0) + " verified XP)",
      "muted small",
    ),
  );
  panel.appendChild(
    paragraph(
      "Verified level and XP reflect verified activity, not DC balances.",
      "muted small",
    ),
  );
  if (typeof data["avatar_evidence_id"] === "string") {
    var picture = document.createElement("img");
    picture.src =
      "/api/v1/evidence/" +
      encodeURIComponent(data["avatar_evidence_id"] as string) +
      "/download?inline=1";
    picture.alt = readString(data, "display_name") + " profile picture";
    picture.className = "profile-picture";
    panel.appendChild(picture);
  }
  if (readString(data, "biography")) {
    panel.appendChild(paragraph(readString(data, "biography")));
  }

  var mastery = isRecord(data) && Array.isArray(data["mastery"]) ? data["mastery"] : [];
  if (mastery.length > 0) {
    var rows: string[][] = [];
    var index: number;
    for (index = 0; index < mastery.length; index += 1) {
      var item = mastery[index];
      if (!isRecord(item) || item["stage"] === null) {
        continue;
      }
      rows.push([
        readString(item, "name"),
        readString(item, "stage_name"),
        formatUtc(readString(item, "awarded_at")),
      ]);
    }
    panel.appendChild(heading("Mastery", 4));
    if (rows.length === 0) {
      panel.appendChild(paragraph("No mastery stages are recorded.", "muted"));
    } else {
      panel.appendChild(wrapTable(tableEl(["Track", "Stage", "Awarded"], rows)));
    }
  }

  if (isRecord(data) && isRecord(data["contributions"])) {
    var contributions = data["contributions"];
    panel.appendChild(heading("Contribution portfolio", 4));
    panel.appendChild(
      paragraph(
        String(contributions["accepted_contributions"] || 0) +
          " accepted contributions, " +
          formatDc(contributions["earned_dc"] as number) +
          " earned through verified work.",
        "muted small",
      ),
    );
    var projects = Array.isArray(contributions["projects"]) ? contributions["projects"] : [];
    var projectRows: string[][] = [];
    var projectIndex: number;
    for (projectIndex = 0; projectIndex < projects.length; projectIndex += 1) {
      var project = projects[projectIndex];
      if (!isRecord(project)) {
        continue;
      }
      projectRows.push([
        readString(project, "title"),
        humanize(readString(project, "category")),
        formatDc(project["amount"] as number),
        formatUtc(readString(project, "accepted_at")),
      ]);
    }
    if (projectRows.length > 0) {
      panel.appendChild(
        wrapTable(tableEl(["Project", "Category", "Award", "Accepted"], projectRows)),
      );
    }
  }

  if (isRecord(data) && isRecord(data["collection"])) {
    var collection = data["collection"];
    panel.appendChild(heading("Collection", 4));
    panel.appendChild(
      paragraph(
        String(collection["distinct_cards"] || 0) +
          " distinct cards. Favorite: " +
          (readString(collection, "favorite_card_name") || "none selected") +
          ".",
        "muted small",
      ),
    );
    var cards = Array.isArray(collection["recent"]) ? collection["recent"] : [];
    var cardRows: string[][] = [];
    var cardIndex: number;
    for (cardIndex = 0; cardIndex < cards.length; cardIndex += 1) {
      var card = cards[cardIndex];
      if (!isRecord(card)) {
        continue;
      }
      cardRows.push([
        readString(card, "name"),
        readString(card, "collection"),
        humanize(readString(card, "rarity")),
      ]);
    }
    if (cardRows.length > 0) {
      panel.appendChild(wrapTable(tableEl(["Card", "Collection", "Rarity"], cardRows)));
    }
  }

  var achievements = Array.isArray(data["achievements"]) ? data["achievements"] : [];
  if (achievements.length > 0) {
    var achievementRows: string[][] = [];
    var achievementIndex: number;
    for (achievementIndex = 0; achievementIndex < achievements.length; achievementIndex += 1) {
      var achievement = achievements[achievementIndex];
      if (!isRecord(achievement)) {
        continue;
      }
      achievementRows.push([
        readString(achievement, "name"),
        readString(achievement, "description"),
        formatUtc(readString(achievement, "awarded_at")),
      ]);
    }
    panel.appendChild(heading("Achievements", 4));
    panel.appendChild(
      wrapTable(tableEl(["Achievement", "Description", "Awarded"], achievementRows)),
    );
  }
  container.appendChild(panel);
}

function renderLeaderboard(container: HTMLElement): void {
  var panel = el("div", "panel");
  panel.appendChild(heading("Verified contribution leaderboard", 2));
  panel.appendChild(
    paragraph(
      "Only members who published a profile are listed. Rank is by verified experience, not by balances.",
      "muted small",
    ),
  );
  var body = el("div");
  panel.appendChild(body);
  container.appendChild(panel);

  function loadLeaderboard(): void {
    showLoading(body, "Loading leaderboard...");
    get<unknown>("/profiles/leaderboard", function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load the leaderboard.",
          loadLeaderboard,
          "/guide/profile.html",
        );
        return;
      }
      var items = readItems(data);
      if (items.length === 0) {
        showEmpty(body, "No member has published a profile yet.");
        return;
      }
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          String(index + 1),
          readString(item, "display_name"),
          String(item["verified_level"] || 0),
          String(item["verified_xp"] || 0),
          String(item["mastery_count"] || 0),
        ]);
      }
      clearChildren(body);
      body.appendChild(
        wrapTable(
          tableEl(["Rank", "Member", "Level", "Verified XP", "Mastery stages"], rows),
        ),
      );
    });
  }

  loadLeaderboard();
}
