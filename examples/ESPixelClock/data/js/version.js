// Footer with firmware and web-file versions. Bump webver.txt when data/ changes, version.h when code changes.
// Both are fetched uncached: static files are otherwise cached by browsers for a day.
(function () {
  function get(u) {
    return fetch(u, { cache: "no-store" })
      .then(function (r) { if (!r.ok) throw 0; return r.text(); })
      .catch(function () { return "unknown"; });
  }
  var slot = document.getElementById("fwversion");
  if (!slot) {
    slot = document.body.appendChild(document.createElement("footer"));
    slot.style.cssText = "padding:8px;font:12px sans-serif;color:#888;text-align:center";
  }
  slot.textContent = "firmware ... \u00b7 web ...";
  function ntp(t) {
    var m = /^(\d+) (\d+)$/.exec(t);
    if (!m) return t;
    var min = Math.floor(m[2] / 60);
    return new Date(m[1] * 1000).toLocaleString() + " (" + (min < 120 ? min + " min" : Math.floor(min / 60) + " h") + " ago)";
  }
  Promise.all([get("/version"), get("/webver.txt"), get("/ntp")]).then(function (v) {
    slot.textContent = "firmware " + v[0] + " \u00b7 web " + v[1] + " \u00b7 last NTP sync " + ntp(v[2]);
  });
})();
