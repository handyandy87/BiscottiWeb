// Buttons and a live readout for each <video> and <audio> on a test page, since the elements come
// with no controls: play, pause, seeks, mute, and the element's events with how often timeupdate
// fires.
function watchMedia(element) {
    var box = document.createElement("div");
    box.className = "panel";
    var buttons = document.createElement("div");
    var readout = document.createElement("pre");
    var events = document.createElement("pre");
    events.className = "events";
    box.appendChild(buttons);
    box.appendChild(readout);
    box.appendChild(events);
    element.parentNode.insertBefore(box, element.nextSibling);

    function button(label, action) {
        var b = document.createElement("button");
        b.textContent = label;
        b.onclick = action;
        buttons.appendChild(b);
    }
    button("Play", function () {
        var started = element.play();
        if (started && started.catch)
            started.catch(function (error) { log("play() refused: " + error.name); });
    });
    button("Pause", function () { element.pause(); });
    button("-10 s", function () { element.currentTime = Math.max(element.currentTime - 10, 0); });
    button("+10 s", function () { element.currentTime = element.currentTime + 10; });
    button("To 30 s", function () { element.currentTime = 30; });
    button("Mute", function () { element.muted = !element.muted; });
    button("Rate 2", function () { element.playbackRate = element.playbackRate == 1 ? 2 : 1; });

    var lines = [];
    function log(line) {
        var now = new Date();
        lines.unshift(now.toTimeString().slice(0, 8) + " " + line);
        lines.length = Math.min(lines.length, 12);
        events.textContent = lines.join("\n");
    }

    var updates = [];
    ["loadstart", "loadedmetadata", "loadeddata", "canplay", "canplaythrough", "play", "playing", "pause",
        "waiting", "seeking", "seeked", "ended", "emptied", "stalled", "suspend", "durationchange",
        "volumechange", "ratechange", "resize", "error"].forEach(function (name) {
        element.addEventListener(name, function () {
            var extra = "";
            if (name == "error" && element.error)
                extra = " code " + element.error.code + " " + (element.error.message || "");
            if (name == "seeked" || name == "seeking")
                extra = " at " + element.currentTime.toFixed(2);
            if (name == "resize")
                extra = " " + element.videoWidth + "x" + element.videoHeight;
            log(name + extra);
        });
    });
    element.addEventListener("timeupdate", function () {
        updates.push(Date.now());
    });

    var names = { network: ["EMPTY", "IDLE", "LOADING", "NO_SOURCE"],
        ready: ["NOTHING", "METADATA", "CURRENT", "FUTURE", "ENOUGH"] };
    function ranges(list) {
        var out = [];
        for (var i = 0; i < list.length; ++i)
            out.push(list.start(i).toFixed(1) + "-" + list.end(i).toFixed(1));
        return out.join(" ") || "none";
    }
    setInterval(function () {
        var now = Date.now();
        while (updates.length && now - updates[0] > 5000)
            updates.shift();
        readout.textContent = "time " + element.currentTime.toFixed(2) + " of " + element.duration
            + (element.paused ? " paused" : " playing") + (element.ended ? " ended" : "")
            + (element.seeking ? " seeking" : "") + (element.muted ? " muted" : "")
            + "\nready " + names.ready[element.readyState] + ", network " + names.network[element.networkState]
            + ", rate " + element.playbackRate
            + "\nbuffered " + ranges(element.buffered) + "\nseekable " + ranges(element.seekable)
            + "\ntimeupdate " + (updates.length / 5).toFixed(1) + " a second";
    }, 250);
}

window.addEventListener("load", function () {
    var elements = document.querySelectorAll("video, audio");
    for (var i = 0; i < elements.length; ++i)
        watchMedia(elements[i]);
});
