const S = {
  titles: [], selected: "", details: null, tab: "Overview",
  modQuery: "", modCat: "All", modEnabledOnly: false,
  profileTab: "Profile", profileOpen: false, modal: null, configMod: null,
  job: null, artCache: new Map(), nextendoPoll: null, importPath: "", profileToggles: { online: true, activity: true }, rebindAction: null
};
const BACKEND_TABS = {
  native: ["Overview", "Saves", "Mods", "Online", "Graphics", "Controls"],
  switch: ["Overview", "Saves", "Mods", "Online", "Graphics"],
  zakuro: ["Overview", "Saves"],
  pokopia: ["Overview", "Saves"]
};
const $ = (s, r = document) => r.querySelector(s);
const $$ = (s, r = document) => [...r.querySelectorAll(s)];
const esc = (v = "") => String(v).replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
function presence(n) { return n?.activity ? "In game" : n?.online ? "Online" : "Offline"; }
const api = (cmd, args = {}) => window.__TAURI__.core.invoke(cmd, args);

const ICONS = {
  home: '<path d="m3 10 9-7 9 7v10a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/>',
  save: '<path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"/><path d="M17 21v-8H7v8"/><path d="M7 3v5h8"/>',
  mods: '<circle cx="7" cy="7" r="3"/><circle cx="17" cy="7" r="3"/><circle cx="12" cy="17" r="3"/><path d="M9 9.5 11 15M15 9.5 13 15"/>',
  wifi: '<path d="M5 12.6a10 10 0 0 1 14 0"/><path d="M8.5 16a5.5 5.5 0 0 1 7 0"/><circle cx="12" cy="19" r="1"/>',
  graphics: '<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>',
  controls: '<path d="M7 12h4M9 10v4"/><circle cx="16" cy="11" r="1"/><circle cx="18" cy="14" r="1"/><path d="M6 8h12a4 4 0 0 1 4 4v1a3 3 0 0 1-5 2l-1-1H8l-1 1a3 3 0 0 1-5-2v-1a4 4 0 0 1 4-4z"/>',
  play: '<path d="M8 5v14l11-7z"/>', build: '<path d="m12 3 8 4.5v9L12 21l-8-4.5v-9z"/><path d="M12 12 4 7.5M12 12l8-4.5M12 12v9"/>',
  folder: '<path d="M3 7a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/>',
  import: '<path d="M12 3v12M7 10l5 5 5-5"/><path d="M5 20h14"/>', bell: '<path d="M18 8a6 6 0 0 0-12 0c0 7-3 7-3 9h18c0-2-3-2-3-9"/><path d="M10 21h4"/>',
  user: '<circle cx="12" cy="8" r="4"/><path d="M4 21c1.5-4 4-6 8-6s6.5 2 8 6"/>', chev: '<path d="m9 18 6-6-6-6"/>', down: '<path d="m6 9 6 6 6-6"/>',
  search: '<circle cx="11" cy="11" r="7"/><path d="m20 20-4-4"/>', sparkles: '<path d="m12 3 1.5 5.5L19 10l-5.5 1.5L12 17l-1.5-5.5L5 10l5.5-1.5z"/><path d="m19 16 .7 2.3L22 19l-2.3.7L19 22l-.7-2.3L16 19l2.3-.7z"/>',
  monitor: '<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>', box: '<path d="m12 3 8 4.5v9L12 21l-8-4.5v-9z"/><path d="M12 12 4 7.5M12 12l8-4.5M12 12v9"/>',
  trash: '<path d="M4 7h16M9 7V4h6v3M7 7l1 14h8l1-14"/>', plus: '<path d="M12 5v14M5 12h14"/>', refresh: '<path d="M20 11a8 8 0 1 0-2 5.3"/><path d="M20 4v7h-7"/>', check: '<path d="m4 12 5 5L20 6"/>',
  settings: '<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.9l.1.1-2.8 2.8-.1-.1a1.7 1.7 0 0 0-1.9-.3 1.7 1.7 0 0 0-1 1.6V21h-4v-.1a1.7 1.7 0 0 0-1-1.6 1.7 1.7 0 0 0-1.9.3l-.1.1L4.2 17l.1-.1a1.7 1.7 0 0 0 .3-1.9A1.7 1.7 0 0 0 3 14H3v-4h.1a1.7 1.7 0 0 0 1.6-1 1.7 1.7 0 0 0-.3-1.9L4.2 7 7 4.2l.1.1A1.7 1.7 0 0 0 9 4.6a1.7 1.7 0 0 0 1-1.6V3h4v.1a1.7 1.7 0 0 0 1 1.6 1.7 1.7 0 0 0 1.9-.3l.1-.1L19.8 7l-.1.1a1.7 1.7 0 0 0-.3 1.9 1.7 1.7 0 0 0 1.6 1h.1v4H21a1.7 1.7 0 0 0-1.6 1z"/>',
  close: '<path d="M6 6l12 12M18 6 6 18"/>', external: '<path d="M14 4h6v6M20 4l-9 9"/><path d="M18 13v6H5V6h6"/>'
};
const icon = (name, cls = "") => `<svg class="${cls}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${ICONS[name] || ""}</svg>`;
const accent = id => ({ "0004000000175E00": "#c0a5f3", "0004000000164800": "#ffab5c", "000400000011C500": "#689eff", "000400000011C400": "#ff78aa", "01008F6008C5E000": "#ab74ff", "0100A3D008C5C000": "#ee6669", "0400A3A01EE4C000": "#7ccfb9", "00040000001B5000": "#ff9a50", "00040000001B5100": "#78beff" }[id] || "#c0a5f3");
const fmtTime = ts => { if (!ts) return "—"; const s = Math.max(0, Math.floor(Date.now() / 1000 - ts)); if (s < 60) return "just now"; if (s < 3600) return `${Math.floor(s / 60)}m ago`; if (s < 86400) return `${Math.floor(s / 3600)}h ago`; return `${Math.floor(s / 86400)}d ago`; };
const backendLabel = b => ({ native: "NATIVE · 3DS", switch: "NINTENDO SWITCH", pokopia: "SWITCH 2", zakuro: "EXPERIMENTAL" }[b] || b);
const groups = [["native", "Nintendo 3DS", "monitor"], ["switch", "Nintendo Switch", "controls"], ["pokopia", "Switch 2", "box"], ["zakuro", "Experimental", "sparkles"]];

function toast(message, kind = "info") {
  const root = $("#toast-root");
  root.setAttribute("role", "status");
  root.setAttribute("aria-live", "polite");
  const el = document.createElement("div");
  el.className = `toast ${kind}`;
  el.innerHTML = `${icon(kind === "error" ? "close" : kind === "success" ? "check" : "sparkles")}<div>${esc(message)}</div>`;
  root.appendChild(el);
  setTimeout(() => { el.style.opacity = "0"; el.style.transform = "translateY(6px)"; setTimeout(() => el.remove(), 240); }, 4200);
}
function syncTitle(d) { const t = S.titles.find(t => t.id === d.id); if (t) { t.imported = d.imported; t.revision = d.revision; t.last_played = d.last_played; } }
async function reloadDetails(id = S.selected) {
  const d = await api("details", { id });
  S.details = d; S.selected = d.id; syncTitle(d);
  if (!["Overview", "Saves", "Mods", "Online", "Graphics", "Controls"].includes(S.tab)) S.tab = "Overview";
  if (d.backend !== "native" && S.tab === "Controls") S.tab = "Overview";
  renderAll();
  if (S.profileOpen) renderProfileModal();
}
async function selectGame(id) {
  try { const d = await api("select_game", { id }); S.selected = id; S.details = d; syncTitle(d); S.tab = "Overview"; S.modQuery = ""; S.modCat = "All"; renderAll(); }
  catch (e) { toast(e, "error"); }
}
function renderAll() { renderSidebar(); renderTopbar(); renderContent(); hydrateArt(); }
function renderSidebar() {
  const html = [];
  html.push(`<div class="brand"><img src="assets/nebby.png" alt="Nebby" onerror="this.style.display='none'"><div class="name">NEBBY</div><div class="rule"></div></div><div class="sidebar-scroll">`);
  for (const [backend, label, ico] of groups) {
    const games = S.titles.filter(t => t.backend === backend);
    if (!games.length) continue;
    html.push(`<div class="group"><div class="group-head">${icon(ico)}<span>${label}</span>${icon("down", "chev")}</div><div class="games">`);
    for (const g of games) {
      const active = g.id === S.selected;
      html.push(`<button class="game-row ${active ? "active" : ""}" data-game="${g.id}" ${active ? 'aria-current="true"' : ""}><img class="cover" data-art="${g.id}|grids|thumb" alt=""><span class="meta"><span class="title">${esc(g.name)}</span><span class="state ${g.imported ? "" : "off"}"><span class="dot"></span>${g.imported ? "Imported" : "Not imported"}</span></span></button>`);
    }
    html.push(`</div></div>`);
  }
  html.push(`</div><div class="sidebar-bottom"><button class="side-action" data-action="settings">${icon("settings")}Global Settings</button><button class="side-action" data-action="logs">${icon("graphics")}View Log</button></div>`);
  $("#sidebar").innerHTML = html.join("");
}
function renderTopbar() {
  const d = S.details, n = d?.nextendo;
  const who = n?.logged_in ? `<img src="${n.avatar || ""}" onerror="this.replaceWith(Object.assign(document.createElement('div'),{className:'avatar',textContent:${JSON.stringify((n.username || 'N')[0].toUpperCase())}}))"><div class="who"><b>${esc(n.username)}</b><span class="${(n.activity || n.online) ? "online" : ""}">${presence(n)}</span></div>${icon("down", "chev")}` : `${icon("user")}<span><b>Nextendo</b><br><span>Sign in</span></span>`;
  $("#topbar").innerHTML = `<div class="crumb"><span>Library</span>${icon("chev")}<strong>${esc(d?.name || "")}</strong></div><div class="top-right"><button class="icon-btn" data-action="notifications" title="Notifications" aria-label="Notifications">${icon("bell")}${d && (d.build_state !== "Ready" && d.build_state !== "Needs setup") ? '<span class="badge"></span>' : ""}</button><button class="account" data-action="${n?.logged_in ? "profile" : "signin"}" aria-label="${n?.logged_in ? "Open Nextendo profile" : "Sign in to Nextendo"}">${who}</button></div>`;
}
function renderContent() {
  const d = S.details;
  if (!d) { $("#content").innerHTML = `<div class="empty">Loading library…</div>`; return; }
  $("#content").style.setProperty("--accent", accent(d.id));
  const tabs = BACKEND_TABS[d.backend] || ["Overview"];
  if (!tabs.includes(S.tab)) S.tab = "Overview";
  const heroArt = d.artwork?.hero;
  const runtime = d.backend === "switch" ? "Nintendo Switch" : d.backend === "native" ? "Nintendo 3DS" : d.backend === "zakuro" ? "Zakuro · Experimental" : d.backend === "pokopia" ? "Pokopia · Switch 2" : backendLabel(d.backend);
  const version = (d.revision || "").replace(/ · NSO.*$/, "");
  const meta = [runtime, version].filter(Boolean).join(" · ");
  const statusRuntime = d.backend === "zakuro" ? "Zakuro" : runtime;
  const hero = `<section class="hero" style="--accent:${accent(d.id)}">
    <div class="art" ${heroArt ? `style="background-image:url('${heroArt}')"` : `data-art="${d.id}|heroes|large"`}></div>
    <div class="hero-inner">
      ${d.artwork?.logo ? `<img class="hero-logo" src="${d.artwork.logo}" alt="${esc(d.name)}">` : `<h1>${esc(d.name)}</h1>`}
      <div class="sub">${esc(meta)}</div>
      <div class="actions">${heroActions(d)}</div>
    </div></section>`;
  const tabsHtml = `<nav class="tabs" role="tablist" aria-label="Game sections">${tabs.map(t => `<button class="tab ${S.tab === t ? "active" : ""}" role="tab" aria-selected="${S.tab === t}" data-tab="${t}">${icon(t.toLowerCase() === "online" ? "wifi" : t.toLowerCase() === "graphics" ? "graphics" : t.toLowerCase() === "controls" ? "controls" : t.toLowerCase() === "saves" ? "save" : t.toLowerCase() === "mods" ? "mods" : "home")}${t}</button>`).join("")}</nav>`;
  const status = `<div class="status-strip" role="status" aria-live="polite">${icon("check")}<span class="${d.build_state === "Ready" ? "ok" : "warn"}">${esc(d.build_state)}</span><span class="sep"></span><span>${esc(statusRuntime)}</span>${d.backend === "switch" && d.prepared && !d.game_code_ready ? `<button class="btn small primary" data-action="rebuild-code">${icon("build")}Rebuild game code</button>` : ""}${S.job ? `<span class="sep"></span><img class="job-cosmog" src="assets/nebby.png" alt=""><span>${esc(S.job.message || S.job.name)}</span>` : ""}<span class="grow"></span><button class="btn small ghost" data-action="check">${icon("refresh")}Check for updates</button></div>`;
  $("#content").innerHTML = hero + tabsHtml + status + `<div id="tab-panel">${renderTab(d)}</div>`;
}
function heroActions(d) {
  const a = [];
  if (d.backend === "switch") {
    if (d.prepared) {
      if (!d.game_code_ready) a.push(`<button class="btn primary" data-action="rebuild-code">${icon("build")}Rebuild game code</button>`);
      else if (d.switch_online) {
        if (d.nextendo?.logged_in) a.push(`<button class="btn primary" data-action="play-online">${icon("wifi")}Play online</button>`);
        else a.push(`<button class="btn primary" data-action="signin">${icon("user")}Sign in to play online</button>`);
      } else a.push(`<button class="btn primary" data-action="play-switch">${icon("play")}Play</button>`);
    } else a.push(`<button class="btn primary" data-action="prepare" ${d.game_path ? "" : "disabled"}>${icon("build")}Prepare game</button>`);
    a.push(`<button class="btn ghost" data-action="choose-game">${icon("folder")}Game files</button>`);
  } else if (d.backend === "native") {
    if (d.imported) {
      a.push(`<button class="btn primary" data-action="play" ${d.can_play ? "" : "disabled"}>${icon("play")}Play</button>`);
      a.push(`<button class="btn ghost" data-action="build">${icon("build")}Build / Update</button>`);
    } else a.push(`<button class="btn primary" data-action="import">${icon("import")}Import game</button>`);
    a.push(`<button class="btn ghost" data-action="settings">${icon("settings")}More</button>`);
  } else if (d.backend === "zakuro") {
    if (d.imported) a.push(`<button class="btn primary" data-action="play-zakuro" ${d.can_play ? "" : "disabled"}>${icon("play")}Play</button>`);
    else a.push(`<button class="btn primary" data-action="import">${icon("import")}Import game</button>`);
    a.push(`<button class="btn ghost" data-action="settings">${icon("settings")}More</button>`);
  } else if (d.backend === "pokopia") {
    if (d.pokopia_ready) a.push(`<button class="btn primary" data-action="play-pokopia">${icon("play")}Play Pokopia</button>`);
    if (d.pokopia_imported) a.push(`<button class="btn ghost" data-action="build-pokopia">${icon("build")}Build / Update</button>`);
    else a.push(`<button class="btn primary" data-action="import-pokopia">${icon("import")}Import project</button>`);
    a.push(`<button class="btn ghost" data-action="settings">${icon("settings")}More</button>`);
  }
  return a.join("");
}
function renderTab(d) {
  switch (S.tab) {
    case "Saves": return renderSaves(d);
    case "Mods": return renderMods(d);
    case "Online": return renderOnline(d);
    case "Graphics": return renderGraphics(d);
    case "Controls": return renderControls(d);
    default: return renderOverview(d);
  }
}
function card(title, ico, body, extra = "") { return `<section class="card"><div class="card-head">${icon(ico)}<span>${title}</span>${extra}</div>${body}</section>`; }
function renderOverview(d) {
  if (d.issue) return `<div class="card" style="margin-top:12px"><div class="card-head">${icon("close")}Import issue</div><div class="muted">${esc(d.issue)}</div></div>`;
  let setup = "";
  if (d.backend === "switch" && !d.prepared) setup = card("Set up this game", "folder", `<div class="muted">Choose your own Pokémon 4.0.0 game file or extracted folder. Everything is prepared locally.</div><div class="mod-actions"><button class="btn small primary" data-action="choose-game">Choose game files</button><button class="btn small ghost" data-action="prepare" ${d.game_path ? "" : "disabled"}>Prepare game</button></div><div class="muted" style="margin-top:8px">${esc(d.game_path || "No game file selected yet.")}</div>`) + `<div style="height:12px"></div>`;
  if (d.backend === "switch" && d.prepared && !d.game_code_ready) setup = card("Game code update needed", "build", `<div class="muted">The game files are ready, but <b style="color:var(--text)">lasgame.so</b> was built by another runtime version. Rebuild it once for the built-in runtime. This can take several minutes.</div><div class="mod-actions"><button class="btn small primary" data-action="rebuild-code">${icon("build")}Rebuild game code</button></div>`) + `<div style="height:12px"></div>`;
  const save = card("Recent Save", "save", `<div class="save-preview"><div class="art" ${d.artwork?.grid ? `style="background-image:url('${d.artwork.grid}')"` : ""}></div><span>${d.save.newest ? "Save data" : "No save yet"}</span></div><div class="row"><div><b>${esc(d.save.newest || "No save file")}</b><div class="desc">${d.save.modified ? `Modified ${fmtTime(d.save.modified)}` : esc(d.save.path)}</div></div></div>${d.save.last_played ? `<div class="muted" style="margin-top:6px">Last played ${fmtTime(d.save.last_played)}</div>` : ""}<button class="btn small ghost" style="margin-top:9px" data-action="open-save">${icon("folder")}Open save folder</button>`);
  const mods = (d.mods || []).slice(0, 2);
  const enh = card("Enhancements", "sparkles", mods.length ? mods.map(m => `<div class="row"><div><b>${esc(m.name)}</b><div class="desc">${esc(m.description)}</div></div><button class="switch ${m.enabled ? "on" : ""}" role="switch" aria-checked="${m.enabled}" aria-label="${esc(m.name)}" data-action="toggle-mod" data-id="${esc(m.id)}" data-source="${m.source}" data-on="${m.enabled}"></button></div>`).join("") : `<div class="muted">No enhancements installed.</div>`, `<button class="btn small ghost" style="margin-left:auto" data-tab="Mods">Manage mods</button>`);
  const g = d.native_graphics;
  const gfx = d.backend === "switch" ? card("Graphics & Display", "graphics", `<div class="row"><span>Resolution</span><b>${esc(d.switch_graphics.resolution)}</b></div><div class="row"><span>60 FPS</span><b>${d.switch_graphics.fps60 ? "On" : "Off"}</b></div><button class="btn small ghost" style="margin-top:9px" data-tab="Graphics">Open graphics</button>`) : card("Graphics & Display", "graphics", `<div class="row"><span>Render resolution</span><b>${g.render_scale}× native</b></div><div class="row"><span>Window</span><b>${g.window_width}×${g.window_height}</b></div><button class="btn small ghost" style="margin-top:9px" data-tab="Graphics">Open graphics</button>`);
  const lw = d.backend === "switch" ? card("Local Wireless", "wifi", `<div class="row"><div><b>NebbyLDN</b><div class="desc">ESP32-S3 radio bridge. Independent of Nextendo.</div></div><button class="switch ${d.local_wireless ? "on" : ""}" role="switch" aria-checked="${d.local_wireless}" aria-label="Enable local wireless" data-action="toggle-local-wireless" data-on="${d.local_wireless}"></button></div><div class="muted" style="margin-top:8px">${d.local_wireless ? "Enabled — launches the radio bridge with the game." : "Off. Enable for local wireless with a retail console."}</div>`) : "";
  const n = d.nextendo || {};
  const next = card("Nextendo", "user", n.logged_in ? `<div class="row"><div style="display:flex;gap:9px;align-items:center"><img src="${n.avatar || ""}" style="width:36px;height:36px;border-radius:50%;object-fit:cover;background:var(--accent)" onerror="this.style.display='none'"><div><b>${esc(n.username)}</b><div class="desc">${esc(n.activity || presence(n))}</div></div></div></div><div class="mod-actions" style="margin-top:9px"><button class="btn small ghost" data-action="profile">View profile</button>${n.needs_reauth ? `<button class="btn small ghost" data-action="reconnect">Reconnect</button>` : ""}</div>` : `<div class="muted">Sign in to see friends, presence and online play.</div><button class="btn small ghost" style="margin-top:9px" data-action="signin">Sign in</button>`);
  if (d.backend === "zakuro") {
    if (!d.imported) return `<div class="cards">${zakuroRuntimeCard(d)}${card("Game files", "import", `<div class="muted">Import a supported 3DS dump to use the experimental Zakuro runtime.</div><div class="mod-actions"><button class="btn small primary" data-action="import">Import game</button></div>`)}</div>`;
    return `<div class="cards">${save}${zakuroRuntimeCard(d)}</div>`;
  }
  if (d.backend === "pokopia") {
    if (!d.pokopia_imported) return `<div class="cards">${pokopiaProjectCard(d)}${pokopiaPerformanceCard(d)}</div>`;
    return `<div class="cards">${save}${pokopiaProjectCard(d)}${pokopiaPerformanceCard(d)}</div>`;
  }
  return setup + `<div class="cards">${save}${enh}${gfx}${next}${lw}</div>`;
}
function zakuroRuntimeCard(d) {
  return card("Runtime", "box", `<div class="row"><span>Backend</span><b>Zakuro</b></div><div class="row"><span>Runtime</span><b>${d.zakuro_ready ? "Detected" : "Missing"}</b></div><div class="row"><span>Game</span><b>${d.imported ? "Imported" : "Not imported"}</b></div><div class="muted" style="margin-top:8px;overflow-wrap:anywhere">${esc(d.zakuro_runtime || "Managed runtime not found")}</div><div class="mod-actions"><button class="btn small ghost" data-action="open-zakuro">${icon("folder")}Open runtime folder</button></div>`);
}
function pokopiaProjectCard(d) {
  return card("Project", "box", `<div class="row"><span>Imported</span><b>${d.pokopia_imported ? "Yes" : "No"}</b></div><div class="row"><span>Runtime</span><b>${d.pokopia_ready ? "Ready" : "Build required"}</b></div><div class="muted" style="margin-top:8px;overflow-wrap:anywhere">${esc(d.pokopia_project || "")}</div><div class="mod-actions">${d.pokopia_imported?`<button class="btn small ghost" data-action="build-pokopia">${icon("build")}Build</button><button class="btn small ghost" data-action="regen-pokopia">${icon("refresh")}Regenerate</button>`:`<button class="btn small ghost" data-action="import-pokopia">${icon("import")}Import project</button>`}<button class="btn small ghost" data-action="pick-pokopia-runtime">${icon("folder")}Existing runtime</button><button class="btn small ghost" data-action="open-pokopia">${icon("folder")}Open project</button></div>`);
}
function pokopiaPerformanceCard(d) {
  return card("Performance", "graphics", `<div class="setting-row"><div><b>Low-end mode</b><div class="desc">Lower memory and rendering overhead.</div></div><button class="switch ${d.pokopia_low_end?"on":""}" role="switch" aria-checked="${d.pokopia_low_end}" aria-label="Low-end mode" data-action="pokopia-low" data-on="${d.pokopia_low_end}"></button></div><div class="setting-row"><div><b>Disable shadows</b><div class="desc">Applies when Pokopia starts.</div></div><button class="switch ${!d.pokopia_no_shadows?"on":""}" role="switch" aria-checked="${!d.pokopia_no_shadows}" aria-label="Shadows" data-action="pokopia-shadows" data-on="${!d.pokopia_no_shadows}"></button></div>`);
}
function renderSaves(d) {
  if (d.backend === "zakuro" && !d.imported) return `<div class="empty">Import a supported 3DS game before opening its saves.</div>`;
  if (d.backend === "pokopia" && !d.pokopia_imported) return `<div class="empty">Import a Pokopia project before opening its profile.</div>`;
  const backupRows = (d.save.backups || []).map(b => `<div class="row"><div><b>${esc(b.name)}</b><div class="desc">${esc(b.path)}</div></div><button class="btn small ghost" data-action="restore-save" data-path="${esc(b.path)}">Restore</button></div>`).join("");
  const isSwitch = d.backend === "switch";
  const isPokopia = d.backend === "pokopia";
  return `<div class="section-title">${icon("save")}Saves</div><div class="cards">${card("Current save", "save", `<div class="muted">${esc(d.save.path)}</div><div class="row"><span>Newest file</span><b>${esc(d.save.newest || "No save yet")}</b></div><div class="row"><span>Modified</span><b>${d.save.modified ? fmtTime(d.save.modified) : "—"}</b></div><div class="row"><span>Last played</span><b>${d.save.last_played ? fmtTime(d.save.last_played) : "—"}</b></div><div class="mod-actions"><button class="btn small ghost" data-action="open-save">${icon("folder")}Open folder</button>${isSwitch ? `<button class="btn small ghost" data-action="backup-save">${icon("save")}Back up</button><button class="btn small ghost" data-action="import-save">${icon("import")}Import save</button>` : ""}</div>${isPokopia ? `<div class="muted" style="margin-top:8px">Pokopia manages this profile inside its own project.</div>` : ""}`)}${isSwitch ? card("Backups", "save", backupRows || `<div class="muted">No backups yet.</div>`) : ""}</div>`;
}
function renderMods(d) {
  const q = S.modQuery.toLowerCase();
  const mods = (d.mods || []).filter(m => (S.modCat === "All" || m.category === S.modCat) && (!S.modEnabledOnly || m.enabled) && (!q || (m.name + " " + m.description).toLowerCase().includes(q)));
  const install = d.backend === "switch" ? `<button class="btn small ghost" data-action="install-switch-mod">${icon("plus")}Install mod</button><button class="btn small ghost" data-action="install-switch-folder">${icon("folder")}Install folder</button>` : `<button class="btn small ghost" data-action="import-native-mod">${icon("plus")}Import mod</button>`;
  const chips = ["All", "Visuals", "Camera", "Gameplay", "Online", "Other"].map(c => `<button class="chip ${S.modCat === c ? "active" : ""}" data-mod-cat="${c}">${c}</button>`).join("");
  const cards = mods.map(m => `<div class="mod-card"><div class="mod-top"><div class="grow"><h4>${esc(m.name)}</h4><p>${esc(m.description)}</p><div class="mod-meta"><span>${esc(m.category)}</span>${m.files ? `<span>${m.files} files</span>` : ""}<span>${m.available ? "Compatible" : "Unavailable"}</span></div></div><button class="switch ${m.enabled ? "on" : ""}" role="switch" aria-checked="${m.enabled}" aria-label="${esc(m.name)}" data-action="toggle-mod" data-id="${esc(m.id)}" data-source="${m.source}" data-on="${m.enabled}" ${m.available ? "" : "disabled"}></button></div><div class="mod-actions">${d.backend === "native" && ["modern-camera", "pokemon-trainer", "overworld-presence"].includes(m.id) ? `<button class="btn small ghost" data-action="configure-mod" data-id="${esc(m.id)}">Configure</button>` : ""}${d.backend === "switch" ? `<button class="btn small ghost" data-action="mod-up" data-id="${esc(m.id)}">Move earlier</button><button class="btn small ghost" data-action="mod-down" data-id="${esc(m.id)}">Move later</button><button class="btn small ghost" data-action="mod-remove" data-id="${esc(m.id)}">${icon("trash")}Remove</button>` : ""}</div></div>`).join("");
  const empty = (d.mods || []).length === 0 ? "No mods installed. Add a mod archive or folder to get started." : "No matching mods. Try All or clear your search.";
  return `<div class="section-title">${icon("mods")}Mods</div><div class="mod-toolbar"><input class="input grow" id="mod-search" placeholder="Search mods…" value="${esc(S.modQuery)}"><label class="muted" style="display:flex;align-items:center;gap:7px;font-size:11px"><input type="checkbox" id="mod-enabled" ${S.modEnabledOnly ? "checked" : ""}>Enabled only</label>${install}<button class="btn small ghost" data-action="open-mods">${icon("folder")}Open folder</button></div><div class="chips" style="margin-bottom:10px">${chips}</div>${cards || `<div class="empty">${empty}</div>`}`;
}
function renderOnline(d) {
  const n = d.nextendo || {};
  const friends = (n.friends || []).length ? n.friends.map(f => `<div class="row"><div><b>${esc(f.name)}</b><div class="desc">${esc(f.friend_code || f.status)}</div></div><span class="pill">${f.online ? "Online" : "Offline"}</span></div>`).join("") : `<div class="muted">No friends are available for this account yet.</div>`;
  const playCard = d.backend === "switch" ? card("Online play", "wifi", `<div class="row"><div><b>Enable online play</b><div class="desc">Uses your linked Nextendo session.</div></div><button class="switch ${d.switch_online ? "on" : ""}" role="switch" aria-checked="${d.switch_online}" aria-label="Enable online play" data-action="toggle-online" data-on="${d.switch_online}"></button></div><div class="muted" style="margin-top:8px">${d.prepared ? "Prepared game is ready." : "Prepare the game before playing online."}</div>`) : "";
  return `<div class="section-title">${icon("wifi")}Nextendo</div><div class="cards settings-cards">${card("Account", "user", n.logged_in ? `<div class="row"><div style="display:flex;gap:10px;align-items:center"><img src="${n.avatar || ""}" style="width:42px;height:42px;border-radius:50%;object-fit:cover;background:var(--accent)" onerror="this.style.display='none'"><div><b>${esc(n.username)}</b><div class="desc">ID ${n.pid}${n.friend_code ? ` · ${esc(n.friend_code)}` : ""}</div></div></div><span class="pill">${presence(n)}</span></div><div class="mod-actions"><button class="btn small ghost" data-action="profile">Open profile</button>${n.needs_reauth ? `<button class="btn small ghost" data-action="reconnect">Reconnect</button>` : ""}<button class="btn small ghost" data-action="signout">Sign out</button></div>` : `<div class="muted">Sign in with Nextendo to use online play and friends.</div><button class="btn small ghost" style="margin-top:9px" data-action="signin">Sign in</button>`) }${playCard}${card("Friends", "user", friends)}</div>`;
}
function renderGraphics(d) {
  if (d.backend === "native") {
    const g = d.native_graphics;
    return `<div class="section-title">${icon("graphics")}Graphics</div><div class="cards settings-cards">${card("Display", "graphics", `<label class="muted">Render resolution</label><select class="select" data-native-g="render_scale">${[1,2,3,4].map(n=>`<option value="${n}" ${g.render_scale===n?"selected":""}>${n}× native</option>`).join("")}</select><label class="muted" style="display:block;margin-top:10px">Window</label><select class="select" data-native-g="window">${[[960,540],[1280,720],[1600,900],[1920,1080]].map(([w,h])=>`<option value="${w}x${h}" ${g.window_width===w&&g.window_height===h?"selected":""}>${w}×${h}</option>`).join("")}</select><div class="muted" style="margin-top:9px">Saved per game. Applies on next launch.</div>`)}</div>`;
  }
  const g = d.switch_graphics;
  return `<div class="section-title">${icon("graphics")}Graphics</div><div class="cards settings-cards">${card("Display", "graphics", `<label class="muted">Resolution</label><select class="select" data-switch-g="resolution">${["auto","1x","1.5x","2x","3x","4x"].map(v=>`<option value="${v}" ${g.resolution===v?"selected":""}>${v}</option>`).join("")}</select><label class="muted" style="display:block;margin-top:10px">Upscaler</label><select class="select" data-switch-g="upscaler">${["auto","bilinear","fsr1","xess"].map(v=>`<option value="${v}" ${g.upscaler===v?"selected":""}>${v}</option>`).join("")}</select><div class="setting-row" style="margin-top:10px"><span>60 FPS</span><button class="switch ${g.fps60?"on":""}" role="switch" aria-checked="${g.fps60}" aria-label="60 FPS" data-action="switch-g" data-field="fps60" data-on="${g.fps60}"></button></div><div class="setting-row"><span>Start fullscreen</span><button class="switch ${g.fullscreen?"on":""}" role="switch" aria-checked="${g.fullscreen}" aria-label="Start fullscreen" data-action="switch-g" data-field="fullscreen" data-on="${g.fullscreen}"></button></div><div class="muted" style="margin-top:9px">Restart the game to apply.</div>`)}</div>`;
}
const CONTROLLER_ACTIONS = ["a","b","x","y","l","r","zl","zr","start","select","lstick","rstick","dpad_up","dpad_down","dpad_left","dpad_right"];
const CONTROLLER_SOURCES = ["south","east","west","north","lb","rb","lt","rt","back","start","ls","rs","up","down","left","right","unbound"];
const GAMEPAD_SOURCES = ["south","east","west","north","lb","rb","lt","rt","back","start","ls","rs","up","down","left","right"];
function controllerFamily(pad) {
  const id = ((pad && pad.id) || "").toLowerCase();
  if (id.includes("dualsense") || id.includes("dualshock") || id.includes("playstation")) return "playstation";
  if (id.includes("nintendo") || id.includes("joy-con") || id.includes("pro controller")) return "nintendo";
  return "xbox";
}
function controllerLabel(source, style) {
  const table = {
    playstation: { south:"Cross", east:"Circle", west:"Square", north:"Triangle", lb:"L1", rb:"R1", lt:"L2", rt:"R2", back:"Share", start:"Options" },
    nintendo: { south:"B", east:"A", west:"Y", north:"X", lb:"L", rb:"R", lt:"ZL", rt:"ZR", back:"−", start:"+" },
    xbox: { south:"A", east:"B", west:"X", north:"Y", lb:"LB", rb:"RB", lt:"LT", rt:"RT", back:"View", start:"Menu" }
  };
  if (source === "unbound") return "Unbound";
  if (["ls","rs","up","down","left","right"].includes(source)) return {ls:"L stick click",rs:"R stick click",up:"D-pad ↑",down:"D-pad ↓",left:"D-pad ←",right:"D-pad →"}[source];
  return (table[style] && table[style][source]) || source;
}
function actionLabel(action) { return action.replaceAll("_"," "); }
function renderControls(d) {
  if (d.backend !== "native") return `<div class="empty">Controller remapping is available for the native 3DS runtime.</div>`;
  const c = d.controller || { bindings: {}, deadzone: 0.18, prompts: "auto" };
  const keybinds = d.keybinds || {};
  const pads = navigator.getGamepads ? [...navigator.getGamepads()].filter(Boolean) : [];
  const pad = pads[0] || null;
  const family = controllerFamily(pad);
  const style = c.prompts === "auto" ? family : c.prompts;
  const padName = pad ? pad.id.replace(/\s*\(.*?\)\s*/g, "").trim() : "No controller detected";
  const bindingRows = `<div class="controller-row head"><span>Action</span><span>Prompt</span><span>Binding</span><span></span></div>` + CONTROLLER_ACTIONS.map(action => {
    const src = c.bindings?.[action] || "unbound";
    const prompt = style === "keyboard" ? (keybinds[action] || "—") : controllerLabel(src, style);
    return `<div class="controller-row"><span class="action">${esc(actionLabel(action))}</span><span class="prompt">${esc(prompt)}</span><select class="select" data-controller-source="${esc(action)}" aria-label="Binding for ${esc(actionLabel(action))}">${CONTROLLER_SOURCES.map(source => `<option value="${source}" ${source===src?"selected":""}>${esc(controllerLabel(source, family))} · ${source}</option>`).join("")}</select><button class="btn small ${S.rebindAction===action?"primary":"ghost"}" data-action="${S.rebindAction===action?"cancel-rebind":"rebind-controller"}" data-id="${esc(action)}">${S.rebindAction===action?"Press a button…":"Change"}</button></div>`;
  }).join("");
  const controller = card("Controller", "controls", `<div class="controller-head"><div><b>${esc(padName)}</b><div class="desc">${pad ? "Connected · " + family : "Connect a controller to capture buttons; dropdown mapping still works."}</div></div><span class="chip ${pad ? "active" : ""}">${pad ? "Connected" : "Keyboard only"}</span></div><div class="grid-2" style="margin-top:10px"><div><label class="muted">Button prompts</label><select class="select" data-controller-style>${["auto","keyboard","xbox","playstation","nintendo"].map(v=>`<option value="${v}" ${c.prompts===v?"selected":""}>${v}</option>`).join("")}</select></div><div><label class="muted">Stick deadzone · ${Number(c.deadzone).toFixed(2)}</label><input class="input" type="range" min="0" max="0.8" step="0.01" value="${c.deadzone}" data-controller-deadzone></div></div><div class="controller-grid">${bindingRows}</div><div class="mod-actions"><button class="btn small ghost" data-action="reset-controller">Reset controller defaults</button></div>`, `<span class="chip" style="margin-left:auto">Per game</span>`);
  const keyboardRows = Object.entries(keybinds).slice(0, 24).map(([action, key]) => `<div class="setting-row"><span>${esc(action.replaceAll("_"," "))}</span><select class="select" style="max-width:150px" data-keybind="${esc(action)}">${["A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z","0","1","2","3","4","5","6","7","8","9","Backspace","Tab","Return","Space","Escape","Delete","Up","Down","Left","Right","F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12"].map(k=>`<option ${k===key?"selected":""}>${k}</option>`).join("")}</select></div>`).join("");
  const keyboard = card("Keyboard", "controls", keyboardRows || `<div class="muted">No keyboard bindings recorded.</div>`, `<button class="btn small ghost" style="margin-left:auto" data-action="reset-keybinds">Reset</button>`);
  return `<div class="section-title">${icon("controls")}Controls</div><div class="cards" style="grid-template-columns:1fr">${controller}${keyboard}</div>`;
}

async function hydrateArt() {
  await Promise.all($$("[data-art]").map(async el => {
    const key = el.dataset.art;
    if (S.artCache.has(key)) { applyArt(el, S.artCache.get(key)); return; }
    const [id, kind, size] = key.split("|");
    try {
      const url = await api("artwork", { id, kind, size });
      if (url) { S.artCache.set(key, url); applyArt(el, url); }
    } catch {}
  }));
}
function applyArt(el, url) {
  if (el.tagName === "IMG") el.src = url;
  else el.style.backgroundImage = `url('${url}')`;
}
function openModal(html) {
  S.profileOpen = html.includes("profile-modal");
  S.lastFocus = document.activeElement;
  const root = $("#modal-root");
  root.innerHTML = `<div class="modal-backdrop" data-close-modal>${html}</div>`;
  const modal = root.querySelector(".modal");
  if (modal) { modal.setAttribute("role", "dialog"); modal.setAttribute("aria-modal", "true"); }
  const first = root.querySelector(".modal button, .modal input, .modal select");
  if (first) first.focus();
}
function closeModal() { S.profileOpen = false; $("#modal-root").innerHTML = ""; if (S.lastFocus && S.lastFocus.focus) S.lastFocus.focus(); }
function renderProfileModal() {
  const n = S.details?.nextendo || {};
  if (!n.logged_in) return;
  const tabs = ["Profile","Friends","Add Friend","Settings","Friend Functions","Blocked Users","Social"];
  const nav = tabs.map(t => `<button class="tab ${S.profileTab===t?"active":""}" data-profile-tab="${t}">${icon(t==="Friends"?"user":t==="Settings"?"settings":t==="Social"?"sparkles":"user")}${t}</button>`).join("");
  let page = "";
  if (S.profileTab === "Profile") page = `<h2>Profile</h2><div class="sub">Nebby account</div><div class="profile-hero"><img src="${n.avatar||""}" onerror="this.replaceWith(Object.assign(document.createElement('div'),{className:'avatar',textContent:${JSON.stringify((n.username||'N')[0].toUpperCase())}}))"><div><h2>${esc(n.username)}</h2><div class="sub">Nextendo ID · ${n.pid}${n.friend_code?` · ${esc(n.friend_code)}`:""}</div><div style="margin-top:8px;color:${(n.activity||n.online)?"var(--success)":"var(--muted)"}">● ${n.activity ? `In game · ${esc(n.activity)}` : (n.online?"Online":"Offline")}</div></div></div>${n.needs_reauth ? `<div class="profile-box" style="border-color:rgba(255,196,0,.35)"><b style="color:var(--text)">Permissions need refreshing</b><br>Reconnect Nextendo to grant friends and presence access. Without it, the friend list and website presence cannot update.</div>` : ""}<div class="profile-box"><b style="color:var(--text)">Account</b><br>This Nextendo account is linked to Nebby and is handed to the built-in Switch runtime when Online is enabled.</div><div class="profile-box"><div class="setting-row"><span>Nextendo ID</span><b>${n.pid}</b></div><div class="setting-row"><span>Friend code</span><b>${esc(n.friend_code || "Not provided")}</b></div><div class="setting-row"><span>Activity</span><b>${esc(n.activity || "Not playing")}</b></div><div class="setting-row"><span>Online play</span><b>${S.details?.switch_online ? "Enabled" : "Disabled"}</b></div><div class="setting-row"><span>Friends</span><b>${(n.friends||[]).length}</b></div></div><div class="mod-actions" style="margin-top:12px">${n.friend_code?`<button class="btn small ghost" data-action="copy-friend">Copy friend code</button>`:""}<button class="btn small ghost" data-action="signout">Sign out</button></div>`;
  if (S.profileTab === "Friends") page = `<h2>Friend List</h2><div class="sub">${(n.friends||[]).length} friends</div><div class="profile-box">${(n.friends||[]).length?n.friends.map(f=>`<div class="row"><div><b>${esc(f.name)}</b><div class="desc">${esc(f.friend_code||f.status)}</div></div><span class="pill">${f.online?"Online":"Offline"}</span></div>`).join(""):"No friends are available for this account yet."}</div>`;
  if (S.profileTab === "Add Friend") page = `<h2>Add Friend</h2><div class="sub">Share your friend code, or enter one to send a request.</div><div class="profile-box"><b style="color:var(--text)">Your friend code</b><br>${esc(n.friend_code||"Not provided by this application")}</div><label class="muted" style="display:block;margin-top:14px">Enter a friend code</label><input class="input" placeholder="SW-0000-0000-0000"><button class="btn small ghost" disabled style="margin-top:8px">Send friend request</button><div class="muted" style="margin-top:6px">Friend requests need the Nextendo social scope.</div>`;
  if (S.profileTab === "Settings") page = `<h2>User Settings</h2><div class="setting-row"><span>Show when I am online</span><button class="switch ${S.profileToggles.online?"on":""}" role="switch" aria-checked="${S.profileToggles.online}" aria-label="Show when online" data-action="profile-toggle" data-field="online"></button></div><div class="setting-row"><span>Share what I am playing</span><button class="switch ${S.profileToggles.activity?"on":""}" role="switch" aria-checked="${S.profileToggles.activity}" aria-label="Share play activity" data-action="profile-toggle" data-field="activity"></button></div><div class="muted" style="margin-top:12px">These preferences are local to Nebby.</div>`;
  if (S.profileTab === "Friend Functions") page = `<h2>Friend Functions</h2><div class="profile-box">Invite a friend to a game, join a lobby and send a message from one place.</div>`;
  if (S.profileTab === "Blocked Users") page = `<h2>Manage Blocked Users</h2><div class="profile-box">You have not blocked any Nextendo users.</div>`;
  if (S.profileTab === "Social") page = `<h2>Posting to Social Media</h2><div class="setting-row"><span>Allow posting play activity</span><button class="switch ${S.profileToggles.activity?"on":""}" role="switch" aria-checked="${S.profileToggles.activity}" aria-label="Share play activity" data-action="profile-toggle" data-field="activity"></button></div><div class="profile-box">Screenshots and play activity are posted only when you choose to share them.</div>`;
  openModal(`<div class="modal profile-modal"><div class="modal-head"><h3>Nextendo</h3><button class="btn small ghost" data-close-modal>${icon("close")}Close</button></div><div class="profile-layout"><div class="profile-nav"><div class="profile-user"><img src="${n.avatar||""}" onerror="this.replaceWith(Object.assign(document.createElement('div'),{className:'avatar',textContent:${JSON.stringify((n.username||'N')[0].toUpperCase())}}))"><b>${esc(n.username)}</b><span>${presence(n)}</span></div>${nav}</div><div class="profile-page">${page}</div></div></div>`);
}
function renderImportModal() {
  const d = S.details;
  if (d.backend === "switch") {
    openModal(`<div class="modal"><div class="modal-head"><h3>Game files</h3><button class="btn small ghost" data-close-modal>${icon("close")}Close</button></div><div class="modal-body"><div class="muted">Choose your own 4.0.0 game file or extracted folder. Update, DLC and keys are optional.</div><div class="grid-2" style="margin-top:12px"><div><label class="muted">Game file or extracted folder</label><input class="input" id="import-path" data-sw="game" placeholder="Path" value="${esc(S.importPath || d.game_path || "")}"></div><div><label class="muted">Data folder</label><input class="input" data-sw="data_root" value="${esc(d.data_root || "")}"></div><div><label class="muted">4.0.0 update</label><input class="input" data-sw="update" value="${esc(d.update || "")}"></div><div><label class="muted">DLC 1</label><input class="input" data-sw="dlc1" value="${esc(d.dlc1 || "")}"></div><div><label class="muted">DLC 2</label><input class="input" data-sw="dlc2" value="${esc(d.dlc2 || "")}"></div><div><label class="muted">prod.keys</label><input class="input" data-sw="keys" value="${esc(d.keys || "")}"></div><div><label class="muted">title.keys</label><input class="input" data-sw="title_keys" value="${esc(d.title_keys || "")}"></div></div><div class="mod-actions" style="margin-top:10px"><button class="btn small ghost" data-action="browse-file">File…</button><button class="btn small ghost" data-action="browse-folder">Folder…</button></div></div><div class="modal-foot"><button class="btn small ghost" data-close-modal>Cancel</button><button class="btn small primary" data-action="save-switch-files">Save game files</button></div></div>`);
    return;
  }
  openModal(`<div class="modal"><div class="modal-head"><h3>Import game</h3><button class="btn small ghost" data-close-modal>${icon("close")}Close</button></div><div class="modal-body"><div class="step"><div class="num">1</div><div><b>Choose your own dump</b><div class="muted">Select a game file, or an extracted folder. Nothing is downloaded.</div><div class="mod-actions" style="margin-top:8px"><button class="btn small ghost" data-action="browse-file">File…</button><button class="btn small ghost" data-action="browse-folder">Folder…</button></div><input class="input" id="import-path" style="margin-top:8px" placeholder="Paste a path if the picker is unavailable" value="${esc(S.importPath)}"></div></div><div class="step"><div class="num">2</div><div><b>Validate and import</b><div class="muted">Nebby validates the dump before adding it to the library.</div></div></div></div><div class="modal-foot"><button class="btn small ghost" data-close-modal>Cancel</button><button class="btn small primary" data-action="import-confirm" ${S.importPath?"":"disabled"}>Import</button></div></div>`);
}
function renderModConfigModal() {
  const d = S.details, id = S.configMod;
  let body = "";
  if (id === "modern-camera" && d.camera) {
    const c = d.camera;
    const range = (k,label,min,max,step=0.01) => `<label class="muted" style="display:block;margin-top:9px">${label}</label><input class="input" type="range" min="${min}" max="${max}" step="${step}" value="${c[k]}" data-cam="${k}">`;
    body = range("mouse_sensitivity","Mouse sensitivity",0.05,5) + range("controller_sensitivity","Controller sensitivity",0.05,5) + range("distance","Distance",80,1200,1) + range("height","Height",-100,300,1) + range("fov_degrees","FOV",25,85,1) + range("smoothing","Smoothing",0,0.5) + `<div class="setting-row"><span>Invert X</span><input type="checkbox" data-cam-b="invert_x" ${c.invert_x?"checked":""}></div><div class="setting-row"><span>Invert Y</span><input type="checkbox" data-cam-b="invert_y" ${c.invert_y?"checked":""}></div><div class="setting-row"><span>Camera-relative movement</span><input type="checkbox" data-cam-b="camera_relative" ${c.camera_relative?"checked":""}></div><div class="setting-row"><span>Camera collision</span><input type="checkbox" data-cam-b="collision" ${c.collision?"checked":""}></div><label class="muted" style="display:block;margin-top:9px">Recenter key</label><input class="input" data-cam="recenter_key" value="${esc(c.recenter_key)}">`;
  } else if (id === "pokemon-trainer" && d.trainer) {
    const t = d.trainer;
    body = `<div class="setting-row"><span>Free camera</span><input type="checkbox" data-trainer="free_camera" ${t.free_camera?"checked":""}></div><div class="setting-row"><span>Infinite player HP</span><input type="checkbox" data-trainer="infinite_hp" ${t.infinite_hp?"checked":""}></div><div class="setting-row"><span>Walk through walls</span><input type="checkbox" data-trainer="walk_through_walls" ${t.walk_through_walls?"checked":""}></div><label class="muted" style="display:block;margin-top:9px">EXP multiplier</label><input class="input" type="number" min="1" max="100" data-trainer="exp_multiplier" value="${t.exp_multiplier}"><label class="muted" style="display:block;margin-top:9px">Model override</label><input class="input" type="number" min="0" max="9999" data-trainer="model_override" value="${t.model_override ?? ""}" placeholder="None">`;
  } else if (id === "overworld-presence" && d.presence) {
    const p = d.presence;
    body = `<div class="setting-row"><span>Host</span><input type="radio" name="presence-host" data-presence="host" ${p.host?"checked":""}></div><div class="setting-row"><span>Join</span><input type="radio" name="presence-host" data-presence="host" ${!p.host?"checked":""}></div><label class="muted" style="display:block;margin-top:9px">Port</label><input class="input" type="number" data-presence="port" value="${p.port}"><label class="muted" style="display:block;margin-top:9px">Host IP:port</label><input class="input" data-presence="peer" value="${esc(p.peer)}"><label class="muted" style="display:block;margin-top:9px">Room</label><input class="input" data-presence="room" value="${esc(p.room)}">`;
  }
  openModal(`<div class="modal small"><div class="modal-head"><h3>Configure ${esc(id)}</h3><button class="btn small ghost" data-close-modal>${icon("close")}</button></div><div class="modal-body">${body}</div><div class="modal-foot"><button class="btn small ghost" data-close-modal>Cancel</button><button class="btn small primary" data-action="save-mod-config" data-id="${esc(id)}">Save</button></div></div>`);
}
function renderNotificationsModal() {
  const d = S.details;
  openModal(`<div class="modal small"><div class="modal-head"><h3>Notifications</h3><button class="btn small ghost" data-close-modal>${icon("close")}</button></div><div class="modal-body"><div class="row"><div><b>${esc(d?.build_state === "Ready" ? "Everything is ready" : "Build or setup needed")}</b><div class="desc">${esc(d?.backend === "switch" ? (d.prepared ? "Game files are prepared." : "Choose game files and prepare the game.") : d?.build_state)}</div></div></div><div class="muted" style="margin-top:10px">No other notifications.</div></div></div>`);
}
function renderSettingsModal() {
  const d = S.details || {};
  openModal(`<div class="modal small"><div class="modal-head"><h3>Global Settings</h3><button class="btn small ghost" data-close-modal>${icon("close")}</button></div><div class="modal-body"><div class="profile-box"><b style="color:var(--text)">Library storage</b><br>${esc(d.library_root || "—")}</div><div class="profile-box"><b style="color:var(--text)">Switch data folder</b><br>${esc(d.data_root || "—")}</div>${d.game_path ? `<div class="profile-box"><b style="color:var(--text)">Game files</b><br>${esc(d.game_path)}</div>` : ""}<div class="setting-row"><span>Game music and UI sounds</span><span class="muted">No sound pack installed</span></div><div class="mod-actions" style="margin-top:12px"><button class="btn small ghost" data-action="open-library">${icon("folder")}Open library</button>${d.data_root ? `<button class="btn small ghost" data-action="open-data">${icon("folder")}Open data folder</button>` : ""}</div><div class="muted" style="margin-top:10px">Nebby does not fake audio or online state.</div></div></div>`);
}

async function runAction(action, el) {
  const d = S.details;
  try {
    if (action === "play") { const r = await api("start_native", { build: false }); toast(r.message, "success"); await pollNextendo(); }
    else if (action === "play-switch") { const r = await api("start_switch", { prepare: false, online: false }); toast(r.message, "success"); await pollNextendo(); }
    else if (action === "build") { const r = await api("start_native", { build: true }); toast(r.message, "success"); }
    else if (action === "prepare") { const r = await api("start_switch", { prepare: true, online: false }); toast(r.message, "success"); }
    else if (action === "rebuild-code") { const r = await api("rebuild_switch_code"); toast(r.message, "success"); }
    else if (action === "play-online") { const r = await api("start_switch", { prepare: false, online: true }); toast(r.message, "success"); await pollNextendo(); }
    else if (action === "play-zakuro") { const r = await api("start_zakuro"); toast(r.message, "success"); await pollNextendo(); }
    else if (action === "play-pokopia") { await startPokopia("launch", []); }
    else if (action === "build-pokopia") { await startPokopia("build", []); }
    else if (action === "regen-pokopia") { await startPokopia("build", ["--regenerate"]); }
    else if (action === "import-pokopia") { const p = await api("pick_folder"); if (p) { const r = await api("import_pokopia", { path: p }); toast(r.message, "success"); } }
    else if (action === "pick-pokopia-runtime") { const p = await api("pick_file"); if (p) { S.details = await api("set_pokopia_runtime", { path: p }); renderAll(); toast("Pokopia runtime selected.", "success"); } }
    else if (action === "open-pokopia") { await api("open_path", { path: d.pokopia_project }); }
    else if (action === "open-zakuro") { await api("open_path", { path: d.zakuro_runtime.replace(/[\\/][^\\/]+$/, "") }); }
    else if (action === "pokopia-low") { S.details = await api("set_pokopia_flags", { low_end: el.dataset.on !== "true", no_shadows: d.pokopia_no_shadows }); renderAll(); }
    else if (action === "pokopia-shadows") { S.details = await api("set_pokopia_flags", { low_end: d.pokopia_low_end, no_shadows: !(el.dataset.on !== "true") }); renderAll(); }
    else if (action === "rebind-controller") { S.rebindAction = el.dataset.id; renderAll(); toast("Press a controller button, or use the dropdown.", "info"); }
    else if (action === "cancel-rebind") { S.rebindAction = null; renderAll(); }
    else if (action === "reset-controller") { S.details = await api("reset_controller"); S.rebindAction = null; renderAll(); toast("Controller defaults restored.", "success"); }
    else if (action === "import") { S.importPath = ""; renderImportModal(); }
    else if (action === "choose-game") { S.importPath = d.game_path || ""; renderImportModal(); }
    else if (action === "browse-file") { const p = await api("pick_file"); if (p) { S.importPath = p; renderImportModal(); } }
    else if (action === "browse-folder") { const p = await api("pick_folder"); if (p) { S.importPath = p; renderImportModal(); } }
    else if (action === "import-confirm") { const p = $("#import-path")?.value || S.importPath; if (!p) return toast("Choose a path first", "error"); const r = await api("import_path", { path: p }); toast(r.message, "success"); closeModal(); const b = await api("bootstrap"); S.titles=b.titles; S.selected=b.selected; S.details=b.details; renderAll(); }
    else if (action === "save-switch-files") { const files = { game: $("#import-path")?.value || "", data_root: "", update: "", dlc1: "", dlc2: "", keys: "", title_keys: "" }; $$("[data-sw]").forEach(el => { files[el.dataset.sw] = el.value; }); S.details = await api("set_switch_files", { files }); closeModal(); renderAll(); toast("Game files saved.", "success"); }
    else if (action === "signin") { const n = await api("nextendo_begin"); S.details.nextendo = n; renderAll(); toast("Continue sign-in in your browser.", "info"); }
    else if (action === "reconnect") { const n = await api("nextendo_begin"); S.details.nextendo = n; renderAll(); if (S.profileOpen) renderProfileModal(); toast("Continue in your browser to grant friends and presence.", "info"); }
    else if (action === "signout") { S.details.nextendo = await api("nextendo_signout"); closeModal(); renderAll(); toast("Signed out of Nextendo.", "info"); }
    else if (action === "profile") renderProfileModal();
    else if (action === "notifications") renderNotificationsModal();
    else if (action === "settings") renderSettingsModal();
    else if (action === "logs") { const text = await api("log_text", { category: "launch" }); openModal(`<div class="modal"><div class="modal-head"><h3>Logs</h3><button class="btn small ghost" data-close-modal>${icon("close")}Close</button></div><div class="modal-body"><div class="chips" style="margin-bottom:8px"><button class="chip active" data-log="launch">Launch log</button><button class="chip" data-log="build">Build log</button></div><pre id="log-body" style="white-space:pre-wrap;font-size:11px;color:#c9c2df;max-height:56vh;overflow:auto">${esc(text || "No log recorded yet.")}</pre></div></div>`); }
    else if (action === "log-load") { const text = await api("log_text", { category: el.dataset.log }); $$('[data-log]').forEach(x=>x.classList.toggle('active',x===el)); const pre=$('#log-body'); if(pre)pre.textContent=text||'No log recorded yet.'; }
    else if (action === "check") { S.details = await api("check_updates"); renderAll(); toast("Build state refreshed."); }
    else if (action === "open-save") { await api("open_path", { path: d.save.path }); }
    else if (action === "backup-save") { S.details = await api("backup_save"); renderAll(); toast("Save backed up.", "success"); }
    else if (action === "import-save") { const p = await api("pick_folder"); if (p) { S.details = await api("import_save", { path: p }); renderAll(); toast("Save imported.", "success"); } }
    else if (action === "restore-save") { S.details = await api("restore_save", { path: el.dataset.path }); renderAll(); toast("Save restored.", "success"); }
    else if (action === "toggle-mod") {
      const id = el.dataset.id, on = el.dataset.on !== "true";
      if (el.dataset.source === "switch") { const slot = d.id === "0100A3D008C5C000" ? "scarlet" : "violet"; S.details = await api("toggle_switch_mod", { name: id, slot, enabled: on }); }
      else S.details = await api("toggle_native_mod", { id, enabled: on });
      renderAll();
    }
    else if (action === "toggle-online") { S.details = await api("set_switch_online", { enabled: el.dataset.on !== "true" }); renderAll(); }
    else if (action === "toggle-local-wireless") { S.details = await api("set_local_wireless", { enabled: el.dataset.on !== "true" }); renderAll(); toast(S.details.local_wireless ? "Local Wireless enabled." : "Local Wireless disabled.", "info"); }
    else if (action === "switch-g") { const g = { ...d.switch_graphics, [el.dataset.field]: el.dataset.on !== "true" }; S.details = await api("set_switch_graphics", { graphics: g }); renderAll(); }
    else if (action === "mod-up" || action === "mod-down") { S.details = await api("move_switch_mod", { name: el.dataset.id, up: action === "mod-up" }); renderAll(); }
    else if (action === "mod-remove") { openModal(`<div class="modal small"><div class="modal-head"><h3>Remove mod</h3><button class="btn small ghost" data-close-modal>${icon("close")}</button></div><div class="modal-body"><div class="muted">Remove <b style="color:var(--text)">${esc(el.dataset.id)}</b> from both games? This deletes its files from the mods folder.</div></div><div class="modal-foot"><button class="btn small ghost" data-close-modal>Cancel</button><button class="btn small primary" data-action="mod-remove-confirm" data-id="${esc(el.dataset.id)}">Remove</button></div></div>`); }
    else if (action === "mod-remove-confirm") { S.details = await api("remove_switch_mod", { name: el.dataset.id }); closeModal(); renderAll(); toast("Mod removed.", "success"); }
    else if (action === "install-switch-mod") { const p = await api("pick_file"); if (p) { S.details = await api("install_switch_mod", { path: p }); renderAll(); toast("Mod installed.", "success"); } }
    else if (action === "install-switch-folder") { const p = await api("pick_folder"); if (p) { S.details = await api("install_switch_mod", { path: p }); renderAll(); toast("Mod installed.", "success"); } }
    else if (action === "import-native-mod") { const p = await api("pick_file"); if (p) { S.details = await api("import_native_mod", { path: p }); renderAll(); toast("Mod installed.", "success"); } }
    else if (action === "open-mods") { await api("open_path", { path: d.mods_path }); }
    else if (action === "open-library") { await api("open_path", { path: d.library_root }); }
    else if (action === "open-data") { await api("open_path", { path: d.data_root }); }
    else if (action === "reset-keybinds") { S.details = await api("reset_keybinds"); renderAll(); toast("Keyboard defaults restored.", "success"); }
    else if (action === "configure-mod") { S.configMod = el.dataset.id; renderModConfigModal(); }
    else if (action === "save-mod-config") { await saveModConfig(el.dataset.id); closeModal(); await reloadDetails(); toast("Settings saved.", "success"); }
    else if (action === "profile-toggle") { S.profileToggles[el.dataset.field] = !S.profileToggles[el.dataset.field]; renderProfileModal(); }
    else if (action === "copy-friend") { await navigator.clipboard.writeText(d.nextendo.friend_code); toast("Friend code copied.", "success"); }
    else if (action === "unsupported") toast("This backend is not wired into Nebby 2.0 yet.", "info");
  } catch (e) { toast(String(e), "error"); }
}
async function startPokopia(action, extra) {
  const flags = [];
  if (S.details?.pokopia_low_end) flags.push("--low-end");
  if (S.details?.pokopia_no_shadows) flags.push("--no-shadows");
  const args = action === "launch" ? [...flags, ...extra] : extra;
  const r = await api("start_pokopia", { action, extra: args });
  toast(r.message, "success");
  if (action === "launch") await pollNextendo();
}
async function saveModConfig(id) {
  const d = S.details;
  if (id === "modern-camera" && d.camera) {
    const c = { ...d.camera };
    $$("[data-cam]").forEach(el => { c[el.dataset.cam] = el.type === "range" ? Number(el.value) : el.value; });
    $$("[data-cam-b]").forEach(el => { c[el.dataset.camB] = el.checked; });
    S.details = await api("set_camera", { settings: c });
  } else if (id === "pokemon-trainer" && d.trainer) {
    const t = { ...d.trainer };
    $$("[data-trainer]").forEach(el => { if (el.type === "checkbox") t[el.dataset.trainer] = el.checked; else if (el.dataset.trainer === "model_override") t.model_override = el.value === "" ? null : Number(el.value); else t[el.dataset.trainer] = Number(el.value); });
    S.details = await api("set_trainer", { settings: t });
  } else if (id === "overworld-presence" && d.presence) {
    const p = { ...d.presence };
    $$("[data-presence]").forEach(el => { if (el.type === "radio") { if (el.checked) p.host = el.value === "true" || el.closest(".setting-row")?.querySelector("span")?.textContent === "Host"; } else if (el.dataset.presence === "port") p.port = Number(el.value); else p[el.dataset.presence] = el.value; });
    S.details = await api("set_presence", { settings: p });
  }
}
async function onSwitchGraphic(field, value) {
  const g = { ...S.details.switch_graphics, [field]: value };
  S.details = await api("set_switch_graphics", { graphics: g }); renderAll();
}
document.addEventListener("click", async e => {
  const closeBtn = e.target.closest("button[data-close-modal]");
  if (closeBtn || e.target.classList.contains("modal-backdrop")) { closeModal(); return; }
  const game = e.target.closest("[data-game]"); if (game) { await selectGame(game.dataset.game); return; }
  const tab = e.target.closest("[data-tab]"); if (tab) { S.tab = tab.dataset.tab; S.rebindAction = null; renderAll(); return; }
  const prof = e.target.closest("[data-profile-tab]"); if (prof) { S.profileTab = prof.dataset.profileTab; renderProfileModal(); return; }
  const cat = e.target.closest("[data-mod-cat]"); if (cat) { S.modCat = cat.dataset.modCat; renderAll(); return; }
  const logBtn = e.target.closest("[data-log]"); if (logBtn) { await runAction("log-load", logBtn); return; }
  const modSearch = e.target.closest("#mod-search"); if (modSearch) return;
  const el = e.target.closest("[data-action]"); if (el) await runAction(el.dataset.action, el);
});
document.addEventListener("keydown", e => { if (e.key === "Escape") { if (S.rebindAction) { S.rebindAction = null; renderAll(); } else closeModal(); } });
document.addEventListener("input", e => {
  if (e.target.id === "mod-search") { S.modQuery = e.target.value; const panel = $("#tab-panel"); if (panel) { panel.innerHTML = renderTab(S.details); const inp = $("#mod-search"); if (inp) { inp.focus(); inp.setSelectionRange(inp.value.length, inp.value.length); } } }
  if (e.target.id === "mod-enabled") { S.modEnabledOnly = e.target.checked; renderAll(); }
  if (e.target.id === "import-path") { S.importPath = e.target.value; const btn = document.querySelector('[data-action="import-confirm"]'); if (btn) btn.disabled = !e.target.value.trim(); }
});
document.addEventListener("change", async e => {
  const t = e.target;
  try {
    if (t.matches("[data-native-g]")) { const g = { ...S.details.native_graphics }; if (t.dataset.nativeG === "render_scale") g.render_scale = Number(t.value); else { const [w,h] = t.value.split("x").map(Number); g.window_width = w; g.window_height = h; } S.details = await api("set_native_graphics", g); renderAll(); }
    if (t.matches("[data-switch-g]")) await onSwitchGraphic(t.dataset.switchG, t.value);
    if (t.matches("[data-keybind]")) { S.details = await api("set_keybind", { action: t.dataset.keybind, key: t.value }); renderAll(); }
    if (t.matches("[data-controller-source]")) { S.details = await api("bind_controller", { action: t.dataset.controllerSource, source: t.value }); S.rebindAction = null; renderAll(); }
    if (t.matches("[data-controller-style]")) { const c = { ...S.details.controller, prompts: t.value }; S.details = await api("set_controller", { settings: c }); renderAll(); }
    if (t.matches("[data-controller-deadzone]")) { const c = { ...S.details.controller, deadzone: Number(t.value) }; S.details = await api("set_controller", { settings: c }); renderAll(); }
    if (t.matches("[data-cam]")) { S.details.camera[t.dataset.cam] = t.type === "range" ? Number(t.value) : t.value; }
    if (t.matches("[data-cam-b]")) { S.details.camera[t.dataset.camB] = t.checked; }
  } catch (err) { toast(String(err), "error"); }
});
async function pollNextendo() {
  if (!S.details) return;
  try {
    const n = await api("nextendo_poll");
    if (JSON.stringify(n) !== JSON.stringify(S.details.nextendo)) { S.details.nextendo = n; renderTopbar(); if (S.profileOpen) renderProfileModal(); else if (!S.modal) renderContent(); }
  } catch {}
}
let padState = [];
function setupGamepadNavigation() {
  setInterval(() => {
    const pads = navigator.getGamepads ? navigator.getGamepads() : [];
    for (const pad of pads) {
      if (!pad) continue;
      const pressed = pad.buttons.map(b => b.pressed);
      if (S.rebindAction) {
        for (let i = 0; i < GAMEPAD_SOURCES.length; i++) {
          if (pressed[i] && !padState[i]) {
            const action = S.rebindAction; S.rebindAction = null;
            api("bind_controller", { action, source: GAMEPAD_SOURCES[i] }).then(d => { S.details = d; renderAll(); toast("Binding updated.", "success"); }).catch(e => toast(String(e), "error"));
            padState = pressed;
            return;
          }
        }
        padState = pressed;
        continue;
      }
      const focusable = $$('button:not([disabled]), .game-row, .tab, .switch, input, select').filter(el => el.offsetParent !== null);
      const cur = document.activeElement;
      const idx = focusable.indexOf(cur);
      const move = d => { if (!focusable.length) return; const n = focusable[(idx + d + focusable.length) % focusable.length] || focusable[0]; n.focus(); n.classList.add("pad-focus"); };
      if (pressed[12] && !padState[12]) move(-1);
      if (pressed[13] && !padState[13]) move(1);
      if (pressed[14] && !padState[14]) move(-1);
      if (pressed[15] && !padState[15]) move(1);
      if (pressed[0] && !padState[0] && cur && cur.click) cur.click();
      if (pressed[1] && !padState[1]) closeModal();
      padState = pressed;
    }
  }, 120);
}
setupGamepadNavigation();
async function start() {
  if (!window.__TAURI__) { document.body.innerHTML = `<div class="empty">Tauri bridge unavailable.</div>`; return; }
  try {
    const b = await api("bootstrap");
    S.titles = b.titles; S.selected = b.selected; S.details = b.details;
    renderAll();
    S.nextendoPoll = setInterval(pollNextendo, 2500);
    await window.__TAURI__.event.listen("job-started", e => { S.job = e.payload; renderAll(); toast(e.payload.message, "info"); });
    await window.__TAURI__.event.listen("job-progress", e => { S.job = e.payload; const strip = $(".status-strip"); if (strip) { const p = strip.querySelector(".progress"); if (p) p.innerHTML = "<i></i>"; const msg = [...strip.querySelectorAll("span")].find(x => x.previousElementSibling?.classList?.contains("progress")); if (msg) msg.textContent = e.payload.message; } });
    await window.__TAURI__.event.listen("job-finished", e => { S.job = null; toast(e.payload.message, e.payload.success ? "success" : "error"); reloadDetails(); setTimeout(reloadDetails, 700); });
    window.addEventListener("focus", pollNextendo);
    document.addEventListener("visibilitychange", () => { if (!document.hidden) pollNextendo(); });
  } catch (e) { $("#content").innerHTML = `<div class="empty">${esc(e)}</div>`; }
}
start();

