/* Lumiblox account page (v2.5.49). (c) Jeffery.
   Same Firebase account as Blox / Lumilox / the launcher
   (project blox-b273c) over the public Firebase REST APIs.
   The password is sent once to the sign-in service, cleared from
   the form, and never stored, shown or logged. The session kept
   in this browser is the refresh token (like the Firebase SDK
   itself keeps), so Refresh/sign-out work without re-typing. */
(function () {
"use strict";
var API_KEY = "AIzaSyDW9ldFmSiKIUZBcLt_BX79cXw9KwrkpgM"; /* public project key, same as the Blox page */
var PROJECT = "blox-b273c";
var OWNER_UID = "EXv0LjIOjJXGydYtXxMyJLDYda42";
var STORE_KEY = "lumibloxAccount49";
var GAMES = {
 "bloxnite-ch2s2": ["Bloxnite: Top Secret", 250], "bloxnite": ["Bloxnite", 150],
 "summit-legends-arena": ["Summit Legends Arena", 100], "emberfall-online": ["Emberfall Online", 100],
 "astra-frontier": ["Astra Frontier", 75], "breakout-zone": ["Breakout Zone", 75],
 "tumble-beans": ["Tumble Beans", 0], "valor-arena": ["Valor Arena", 0],
 "star-dungeon": ["Star Dungeon", 0], "apex-drift": ["Apex Drift", 0],
 "realm-racers": ["Realm Racers", 0], "dungeon-delvers": ["Dungeon Delvers", 0],
 "mech-league": ["Mech League", 0], "pirate-tides": ["Pirate Tides", 0],
 "zombie-outbreak": ["Zombie Outbreak", 0], "exile-realms": ["Exile Realms", 0],
 "turbo-rocket-cars": ["Turbo Rocket Cars", 0], "driftbreath": ["Driftbreath", 0],
 "deadbound-rails": ["Deadbound Rails", 0], "lumicode": ["Lumicode", 0]
};
function $(id) { return document.getElementById(id); }
function esc(s) { return String(s == null ? "" : s).replace(/[&<>"']/g, function (c) {
  return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]; }); }
function showErr(id, msg) { var e = $(id); if (!e) return; e.hidden = !msg; e.textContent = msg || ""; }

/* Firestore REST value decoding (only the shapes profiles use). */
function dec(v) {
  if (!v || typeof v !== "object") return null;
  if ("stringValue" in v) return v.stringValue;
  if ("integerValue" in v) return Number(v.integerValue);
  if ("doubleValue" in v) return Number(v.doubleValue);
  if ("booleanValue" in v) return v.booleanValue === true;
  if ("nullValue" in v) return null;
  if ("timestampValue" in v) return Date.parse(v.timestampValue) || 0;
  if ("arrayValue" in v) return ((v.arrayValue && v.arrayValue.values) || []).map(dec);
  if ("mapValue" in v) { var o = {}, f = (v.mapValue && v.mapValue.fields) || {};
    for (var k in f) o[k] = dec(f[k]); return o; }
  return null;
}
function decDoc(doc) { var o = {}, f = (doc && doc.fields) || {};
  for (var k in f) o[k] = dec(f[k]); return o; }

function plusState(p, uid) {
  var plus = (p && p.lumibloxPlus && typeof p.lumibloxPlus === "object") ? p.lumibloxPlus : {};
  var renewsAt = typeof plus.renewsAt === "number" ? plus.renewsAt : 0;
  /* Owner pays for Plus too: a free owner record with no Plus
     charge in the spend log is not active (same rule as launcher). */
  var paid = uid !== OWNER_UID || (Array.isArray(p && p.spendLog) &&
    p.spendLog.some(function (e) { return e && /Lumiblox Plus/.test(String(e.name || "")); }));
  return { active: paid && plus.active === true && renewsAt > Date.now(),
    renewsAt: renewsAt, cancelled: plus.cancelled === true,
    theme: typeof plus.theme === "string" ? plus.theme : "violet" };
}
function plusIcon() {
  return '<span class="plus-icon" role="img" aria-label="Lumiblox Plus" title="Lumiblox Plus">' +
    '<img src="assets/logo.svg" alt=""><b>+</b></span>';
}
function color(v, def) { return /^#[0-9a-fA-F]{3,8}$/.test(String(v || "")) ? v : def; }

function render(profile, email, uid) {
  var p = profile || {};
  var name = typeof p.username === "string" && p.username ? p.username : "Blox player";
  var plus = plusState(p, uid);
  var c = (p.colors && typeof p.colors === "object") ? p.colors : {};
  $("acct-avatar").innerHTML =
    '<i class="hd" style="background:' + color(c.head, "#f5cd30") + '"></i>' +
    '<i class="to" style="background:' + color(c.torso, "#0b7fd4") + '"></i>' +
    '<i class="al" style="background:' + color(c.arms, "#f5cd30") + '"></i>' +
    '<i class="ar" style="background:' + color(c.arms, "#f5cd30") + '"></i>' +
    '<i class="ll" style="background:' + color(c.legs, "#a4bd47") + '"></i>' +
    '<i class="lr" style="background:' + color(c.legs, "#a4bd47") + '"></i>';
  $("acct-name").innerHTML = esc(name) + (plus.active ? " " + plusIcon() : "");
  $("acct-email-show").textContent = email || "";
  $("acct-badges").textContent = uid === OWNER_UID ? "Owner" : "";
  $("acct-coins").textContent = (typeof p.coins === "number" ? Math.floor(p.coins) : 0) + " Coins";
  $("acct-friends").textContent = Array.isArray(p.friends) ? String(p.friends.length) : "0";
  var when = plus.renewsAt ? new Date(plus.renewsAt).toLocaleDateString() : "";
  $("acct-plus").innerHTML = plus.active
    ? '<p class="acct-plus-on">' + plusIcon() + " Active</p><p class=\"acct-note\">" +
      (plus.cancelled ? "Active until " + esc(when) + ", then stops. No more charges."
        : "Renews " + esc(when) + " for 1,000 Coins (+100 monthly grant).") +
      " 25% off launcher games, free private-server lobbies, extra customization.</p>"
    : '<p class="acct-plus-off">Not subscribed</p><p class="acct-note">' +
      "1,000 Coins/month: +100 Coins monthly grant, 25% off launcher games, " +
      "free private-server lobbies, extra customization and the Plus icon by your username. " +
      "The owner pays for Plus too.</p>";
  var owned = Array.isArray(p.ownedLauncherGames) ? p.ownedLauncherGames.filter(function (x) { return typeof x === "string"; }) : [];
  $("acct-library").innerHTML = owned.length ? owned.map(function (id) {
      var g = GAMES[id] || [id, 0];
      return '<div class="acct-row"><span><b>' + esc(g[0]) + "</b>" +
        (g[1] ? "<small>Premium · " + g[1] + " Coins</small>" : "<small>Free</small>") +
        '</span><span class="acct-owned">OWNED</span></div>';
    }).join("")
    : '<p class="acct-empty">No premium launcher games owned yet — free games are in the launcher Store.</p>';
  var tx = Array.isArray(p.spendLog) ? p.spendLog.slice(0, 100) : [];
  $("acct-tx").innerHTML = tx.length ? tx.map(function (t) {
      var at = t && typeof t.at === "number" ? new Date(t.at).toLocaleString() : "";
      return '<div class="acct-row"><span><b>' + esc((t && t.name) || "Coins") + "</b>" +
        (at ? "<small>" + esc(at) + "</small>" : "") + '</span>' +
        '<span class="acct-price">-' + esc(Math.floor(Number(t && t.price) || 0)) + " Coins</span></div>";
    }).join("")
    : '<p class="acct-empty">No transactions yet — buying a launcher game or Lumiblox Plus will show up here.</p>';
  $("acct-signin").hidden = true;
  $("acct-main").hidden = false;
}
function showSignIn() { $("acct-main").hidden = true; $("acct-signin").hidden = false; }

var session = null;
try { session = JSON.parse(localStorage.getItem(STORE_KEY) || "null"); } catch (e) { session = null; }
function saveSession(s) { session = s;
  try { if (s) localStorage.setItem(STORE_KEY, JSON.stringify(s));
        else localStorage.removeItem(STORE_KEY); } catch (e) {} }

function fetchProfile(uid, idToken) {
  return fetch("https://firestore.googleapis.com/v1/projects/" + PROJECT +
      "/databases/(default)/documents/profiles/" + encodeURIComponent(uid),
      { headers: { Authorization: "Bearer " + idToken } })
    .then(function (r) { if (!r.ok) throw new Error("profile " + r.status); return r.json(); })
    .then(decDoc);
}
function loadAccount(idToken) {
  return fetchProfile(session.uid, idToken).then(function (profile) {
    showErr("acct-err2", ""); render(profile, session.email, session.uid);
  });
}
function refreshSession() {
  if (!session || !session.refreshToken) return Promise.reject(new Error("no session"));
  return fetch("https://securetoken.googleapis.com/v1/token?key=" + API_KEY, {
    method: "POST", headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: "grant_type=refresh_token&refresh_token=" + encodeURIComponent(session.refreshToken)
  }).then(function (r) { return r.json().then(function (j) {
      if (!r.ok || !j.id_token) throw new Error("refresh failed");
      session.refreshToken = j.refresh_token || session.refreshToken;
      session.uid = j.user_id || session.uid; saveSession(session);
      return j.id_token; }); });
}
function authError(code) {
  if (/INVALID_LOGIN_CREDENTIALS|INVALID_PASSWORD|EMAIL_NOT_FOUND/.test(code))
    return "That email or password is not right. Check both and try again.";
  if (/TOO_MANY_ATTEMPTS/.test(code)) return "Too many tries — wait a bit, then sign in again.";
  if (/USER_DISABLED/.test(code)) return "This account is disabled.";
  if (/INVALID_EMAIL/.test(code)) return "That email does not look right.";
  return "Sign-in failed. Check your connection and try again.";
}

$("acct-form").addEventListener("submit", function (e) {
  e.preventDefault();
  var email = $("acct-email").value.trim(), pass = $("acct-pass").value;
  var btn = $("acct-submit"); btn.disabled = true; btn.textContent = "Signing in…";
  showErr("acct-err", "");
  fetch("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=" + API_KEY, {
    method: "POST", headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ email: email, password: pass, returnSecureToken: true })
  }).then(function (r) { return r.json().then(function (j) { return { ok: r.ok, j: j }; }); })
  .then(function (res) {
    $("acct-pass").value = ""; /* never keep the password around */
    if (!res.ok || !res.j.idToken) throw new Error((res.j.error && res.j.error.message) || "sign-in failed");
    saveSession({ uid: res.j.localId, email: res.j.email || email, refreshToken: res.j.refreshToken });
    return loadAccount(res.j.idToken);
  }).catch(function (err) {
    $("acct-pass").value = "";
    showErr("acct-err", authError(String(err && err.message || err)));
  }).then(function () { btn.disabled = false; btn.textContent = "Sign in"; });
});
$("acct-signout").addEventListener("click", function () { saveSession(null); showSignIn(); });
$("acct-refresh").addEventListener("click", function () {
  refreshSession().then(loadAccount).catch(function () {
    saveSession(null); showSignIn();
    showErr("acct-err", "Your saved sign-in expired — sign in again."); });
});

/* Returning visit: refresh the saved session, else show sign-in. */
if (session && session.refreshToken) {
  refreshSession().then(loadAccount).catch(function () { saveSession(null); showSignIn(); });
}
/* Test hook for the screenshot harness (renders given profile data). */
window.__lumibloxAccountTest = { render: render, decDoc: decDoc, plusState: plusState };
})();
