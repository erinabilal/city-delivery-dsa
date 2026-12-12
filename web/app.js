"use strict";

var api = null;
var data = {
    ready: false,
    time: 0,
    nodes: [],
    roads: [],
    trucks: [],
    orders: [],
    log: [],
    waitingExpress: 0,
    waitingNormal: 0,
    method: 0,
    comparison: {ready: false, nearest: {cost: 0, milliseconds: 0, stops: [], path: []}, twoOpt: {cost: 0, milliseconds: 0, stops: [], path: []}}
};
var selectedTruck = 0;
var selectedOrder = 0;
var tab = "packages";
var playing = false;
var timer = 0;
var busy = false;
var sortState = {
    packages: {key: "id", dir: "asc"},
    trucks: {key: "id", dir: "asc"},
    log: {key: "time", dir: "asc"}
};
var ROW_CAP = 400;

var statusEl = document.getElementById("status");
var themeName = document.getElementById("theme-name");
var canvas = document.getElementById("map");
var playIcon = document.getElementById("play-icon");
var playLabel = document.getElementById("play-label");

function setStatus(text) {
    statusEl.textContent = text;
}

function paint(name) {
    return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
}

function applyTheme(theme, remember) {
    document.documentElement.setAttribute("data-theme", theme);
    themeName.textContent = theme === "dark" ? "Dark" : "Light";
    if (remember) {
        localStorage.setItem("delivery-theme", theme);
    }
    draw();
}

function closeMenus() {
    var pops = document.querySelectorAll(".menu-pop");
    var buttons = document.querySelectorAll(".menu-btn");
    for (var i = 0; i < pops.length; i++) {
        pops[i].hidden = true;
    }
    for (var j = 0; j < buttons.length; j++) {
        buttons[j].setAttribute("aria-expanded", "false");
    }
}

function whole(raw) {
    var text = String(raw).trim();
    if (!/^-?\d+$/.test(text)) {
        return null;
    }
    return Number(text);
}

function requireApi() {
    if (!api) {
        setStatus("The simulation module is missing from this folder.");
        return false;
    }
    return true;
}

function requireMap() {
    if (!requireApi()) {
        return false;
    }
    if (!data.ready) {
        setStatus("Load a map first.");
        return false;
    }
    return true;
}

function readCapacity() {
    var value = whole(document.getElementById("capacity").value);
    if (value === null || value <= 0) {
        setStatus("Enter a truck capacity greater than zero.");
        return null;
    }
    return value;
}

function apply(text) {
    var parsed;
    try {
        parsed = JSON.parse(text);
    } catch (err) {
        setStatus("The simulation returned a result the page could not read.");
        return null;
    }
    if (!parsed.ok) {
        setStatus(parsed.error || "The simulation could not do that.");
        return null;
    }
    data = parsed;
    if (!data.trucks.some(function (truck) { return truck.id === selectedTruck; })) {
        var driving = data.trucks.find(function (truck) { return truck.onRoad; });
        selectedTruck = driving ? driving.id : (data.trucks[0] ? data.trucks[0].id : 0);
    }
    render();
    setStatus(statusLine());
    return data;
}

function countStates() {
    var pending = 0;
    var transit = 0;
    var delivered = 0;
    var delayed = 0;
    data.orders.forEach(function (order) {
        if (order.state === "Delivered") {
            delivered += 1;
        } else if (order.state === "In Transit") {
            transit += 1;
        } else if (order.state === "Delayed") {
            delayed += 1;
        } else {
            pending += 1;
        }
    });
    return {pending: pending, transit: transit, delivered: delivered, delayed: delayed};
}

function statusLine() {
    if (!data.ready) {
        return "Load a map first.";
    }
    var counts = countStates();
    var driving = data.trucks.filter(function (truck) { return truck.onRoad && !truck.waiting; }).length;
    var line = "Time " + data.time + " · Driving " + driving + " · Delivered " + counts.delivered +
        ", in transit " + counts.transit + ", pending " + counts.pending;
    if (counts.delayed > 0) {
        line += ", delayed " + counts.delayed;
    }
    return line;
}

function stopPlay() {
    playing = false;
    if (timer) {
        clearInterval(timer);
        timer = 0;
    }
    playIcon.innerHTML = '<path d="M3.2 1.8v8.4L9.6 6z"/>';
    playLabel.textContent = "Play";
    document.getElementById("run-play-label").textContent = "Play";
}

function startPlay() {
    if (!requireMap()) {
        return;
    }
    playing = true;
    playIcon.innerHTML = '<path d="M4 2v8M8 2v8"/>';
    playLabel.textContent = "Pause";
    document.getElementById("run-play-label").textContent = "Pause";
    if (timer) {
        clearInterval(timer);
    }
    var speed = Number(document.getElementById("speed").value) || 1;
    timer = setInterval(tick, Math.max(40, Math.round(400 / speed)));
}

function togglePlay() {
    if (playing) {
        stopPlay();
        setStatus(statusLine());
        return;
    }
    startPlay();
}

function tick() {
    if (!api || !data.ready) {
        stopPlay();
        return;
    }
    var waiting = data.waitingExpress + data.waitingNormal;
    var moving = data.trucks.some(function (truck) { return truck.onRoad && !truck.waiting; });
    var blocked = data.trucks.some(function (truck) { return truck.waiting; });
    var text;
    if (moving) {
        text = api.step();
    } else if (waiting > 0) {
        var before = waiting;
        var methodText = api.setMethod(chosenMethod());
        var methodSet;
        try {
            methodSet = JSON.parse(methodText);
        } catch (err) {
            stopPlay();
            setStatus("The simulation returned a result the page could not read.");
            return;
        }
        if (!methodSet.ok) {
            stopPlay();
            setStatus(methodSet.error || "The simulation could not do that.");
            return;
        }
        text = api.dispatch();
        var sent;
        try {
            sent = JSON.parse(text);
        } catch (err) {
            stopPlay();
            setStatus("The simulation returned a result the page could not read.");
            return;
        }
        if (!sent.ok) {
            stopPlay();
            setStatus(sent.error || "The simulation could not do that.");
            return;
        }
        var still = sent.waitingExpress + sent.waitingNormal;
        var nowDriving = sent.trucks.some(function (truck) { return truck.onRoad && !truck.waiting; });
        var nowBlocked = sent.trucks.some(function (truck) { return truck.waiting; });
        if (still === before && !nowDriving) {
            stopPlay();
            data = sent;
            render();
            if (nowBlocked) {
                setStatus("A truck is waiting for a road to reopen.");
            } else {
                setStatus("Stopped. " + still + " orders are still waiting.");
            }
            return;
        }
        data = sent;
        render();
        setStatus(statusLine());
        return;
    } else if (blocked) {
        stopPlay();
        setStatus("A truck is waiting for a road to reopen.");
        return;
    } else {
        stopPlay();
        setStatus("All trucks are idle.");
        return;
    }
    if (!apply(text)) {
        stopPlay();
    }
}

function nodeName(id) {
    for (var i = 0; i < data.nodes.length; i++) {
        if (data.nodes[i].id === id) {
            return data.nodes[i].name;
        }
    }
    return String(id);
}

function compareValues(left, right) {
    if (typeof left === "number" && typeof right === "number") {
        return left - right;
    }
    return String(left).localeCompare(String(right));
}

function sortedRows(rows, tableName) {
    var state = sortState[tableName];
    var copy = rows.slice();
    copy.sort(function (a, b) {
        var cmp = compareValues(a[state.key], b[state.key]);
        return state.dir === "desc" ? -cmp : cmp;
    });
    return copy;
}

function markSort(table) {
    var state = sortState[table.id.replace("table-", "")];
    var headers = table.querySelectorAll("th");
    for (var i = 0; i < headers.length; i++) {
        var mark = headers[i].querySelector(".sort-mark");
        if (mark) {
            mark.remove();
        }
        if (headers[i].getAttribute("data-key") === state.key) {
            var span = document.createElement("span");
            span.className = "sort-mark" + (state.dir === "asc" ? " asc" : "");
            headers[i].appendChild(span);
        }
    }
}

function fillRows(table, rows, selectedAttr, selectedValue, cells) {
    var body = table.querySelector("tbody");
    body.textContent = "";
    var shown = rows;
    var note = "";
    if (rows.length > ROW_CAP) {
        shown = rows.slice(0, ROW_CAP);
        if (selectedValue) {
            var picked = rows.find(function (row) { return row[selectedAttr] === selectedValue; });
            if (picked && shown.indexOf(picked) < 0) {
                shown = [picked].concat(shown.slice(0, ROW_CAP - 1));
            }
        }
        note = "Showing " + shown.length + " of " + rows.length + " rows. Search finds any tracking id.";
    }
    shown.forEach(function (row) {
        var tr = document.createElement("tr");
        if (selectedValue && row[selectedAttr] === selectedValue) {
            tr.className = "is-selected";
        }
        cells(row).forEach(function (cell) {
            var td = document.createElement("td");
            if (cell.mono) {
                td.className = "mono";
            }
            if (cell.extra) {
                td.className = (td.className ? td.className + " " : "") + "col-extra";
            }
            if (cell.note) {
                td.className = (td.className ? td.className + " " : "") + "note";
            }
            td.textContent = cell.text;
            tr.appendChild(td);
        });
        if (table.id === "table-trucks") {
            tr.addEventListener("click", function () {
                selectedTruck = row.id;
                render();
            });
        }
        body.appendChild(tr);
    });
    markSort(table);
    var selected = body.querySelector(".is-selected");
    if (selected) {
        selected.scrollIntoView({block: "nearest"});
    }
    return note;
}

function renderTables() {
    var packages = sortedRows(data.orders, "packages");
    var trucks = sortedRows(data.trucks.map(function (truck) {
        return {
            id: truck.id,
            capacity: truck.capacity,
            location: truck.location,
            load: truck.load,
            cost: truck.cost,
            motion: truck.waiting ? "Waiting" : (truck.onRoad ? "Driving" : "Idle"),
            raw: truck
        };
    }), "trucks");
    var log = sortedRows(data.log, "log");
    var note = "";
    if (tab === "packages") {
        note = fillRows(document.getElementById("table-packages"), packages, "id", selectedOrder, function (order) {
            return [
                {text: String(order.id), mono: true},
                {text: order.state},
                {text: order.sender, extra: true},
                {text: order.recipient, extra: true},
                {text: String(order.weight), mono: true},
                {text: String(order.priority), mono: true},
                {text: String(order.dest), mono: true}
            ];
        });
    } else if (tab === "trucks") {
        note = fillRows(document.getElementById("table-trucks"), trucks, "id", selectedTruck, function (truck) {
            return [
                {text: String(truck.id), mono: true},
                {text: String(truck.capacity), mono: true},
                {text: String(truck.location), mono: true},
                {text: String(truck.load), mono: true},
                {text: String(truck.cost), mono: true},
                {text: truck.motion}
            ];
        });
    } else {
        note = fillRows(document.getElementById("table-log"), log, "id", 0, function (entry) {
            return [
                {text: String(entry.time), mono: true},
                {text: String(entry.id), mono: true},
                {text: entry.event},
                {text: entry.note, note: true}
            ];
        });
    }
    document.getElementById("table-note").textContent = note;
}

function formatMs(ms) {
    var value = Number(ms) || 0;
    if (value < 10) {
        return value.toFixed(3);
    }
    return value.toFixed(1);
}

function renderTruck() {
    var heading = document.getElementById("truck-heading");
    var facts = document.getElementById("truck-facts");
    var truck = data.trucks.find(function (item) { return item.id === selectedTruck; });
    facts.textContent = "";
    if (!data.ready) {
        heading.textContent = "Truck";
        facts.textContent = "Load a map first.";
        return;
    }
    if (!truck) {
        heading.textContent = "Truck";
        facts.textContent = "Add a truck to carry orders.";
        return;
    }
    heading.textContent = "Truck " + truck.id;
    var lines = [
        "Capacity " + truck.capacity,
        "Load " + truck.load,
        "Cost " + truck.cost,
        truck.waiting ? "Waiting" : (truck.onRoad ? "Driving" : "Idle"),
        "Location " + nodeName(truck.location)
    ];
    var both = data.comparison;
    if (both && both.ready) {
        var saved = both.nearest.cost > 0
            ? ((both.nearest.cost - both.twoOpt.cost) / both.nearest.cost * 100).toFixed(1)
            : "0.0";
        lines.push("Nearest " + both.nearest.cost + " (" + formatMs(both.nearest.milliseconds) +
            " ms). 2-opt " + both.twoOpt.cost + " (" + formatMs(both.twoOpt.milliseconds) +
            " ms). Saved " + saved + "%.");
    }
    lines.forEach(function (line) {
        var span = document.createElement("span");
        span.textContent = line;
        facts.appendChild(span);
    });
    var stopsLabel = document.createElement("span");
    stopsLabel.className = "block";
    stopsLabel.textContent = "Stops";
    var stops = document.createElement("span");
    stops.className = "mono block";
    stops.textContent = truck.stops.length ? truck.stops.join(" ") : "none";
    var stackLabel = document.createElement("span");
    stackLabel.className = "block";
    stackLabel.textContent = "Stack";
    var stack = document.createElement("span");
    stack.className = "mono block";
    stack.textContent = truck.stack.length ? truck.stack.join(" ") : "empty";
    facts.appendChild(stopsLabel);
    facts.appendChild(stops);
    facts.appendChild(stackLabel);
    facts.appendChild(stack);
}

function render() {
    document.getElementById("table-packages").hidden = tab !== "packages";
    document.getElementById("table-trucks").hidden = tab !== "trucks";
    document.getElementById("table-log").hidden = tab !== "log";
    var tabs = document.querySelectorAll(".tab");
    for (var i = 0; i < tabs.length; i++) {
        var on = tabs[i].getAttribute("data-tab") === tab;
        tabs[i].className = on ? "tab is-on" : "tab";
        tabs[i].setAttribute("aria-selected", on ? "true" : "false");
    }
    renderTables();
    renderTruck();
    draw();
}

function viewOf() {
    var frame = canvas.parentElement.getBoundingClientRect();
    var width = Math.max(1, frame.width);
    var height = Math.max(1, frame.height);
    var nodes = data.nodes;
    var minX = 0;
    var minY = 0;
    var maxX = 1;
    var maxY = 1;
    if (nodes.length) {
        minX = nodes[0].x;
        minY = nodes[0].y;
        maxX = nodes[0].x;
        maxY = nodes[0].y;
        nodes.forEach(function (node) {
            minX = Math.min(minX, node.x);
            minY = Math.min(minY, node.y);
            maxX = Math.max(maxX, node.x);
            maxY = Math.max(maxY, node.y);
        });
    }
    var pad = 28;
    var worldW = Math.max(1e-6, maxX - minX);
    var worldH = Math.max(1e-6, maxY - minY);
    var innerW = Math.max(1, width - pad * 2);
    var innerH = Math.max(1, height - pad * 2);
    var scale = Math.min(innerW / worldW, innerH / worldH);
    var originX = pad + (innerW - worldW * scale) / 2;
    var originY = height - pad - (innerH - worldH * scale) / 2;
    return {
        width: width,
        height: height,
        toScreen: function (x, y) {
            return {
                x: originX + (x - minX) * scale,
                y: originY - (y - minY) * scale
            };
        }
    };
}

function draw() {
    var frame = canvas.parentElement.getBoundingClientRect();
    var dpr = window.devicePixelRatio || 1;
    var width = Math.max(1, frame.width);
    var height = Math.max(1, frame.height);
    canvas.width = Math.round(width * dpr);
    canvas.height = Math.round(height * dpr);
    var ctx = canvas.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.fillStyle = paint("--map-bg");
    ctx.fillRect(0, 0, width, height);
    if (!data.ready) {
        return;
    }
    var view = viewOf();
    var nodes = data.nodes;
    var byId = new Map();
    nodes.forEach(function (node) { byId.set(node.id, node); });
    var n = nodes.length;

    function strokeRoads(open, color, widthPx) {
        ctx.beginPath();
        data.roads.forEach(function (road) {
            if (road.open !== open) {
                return;
            }
            var a = byId.get(road.from);
            var b = byId.get(road.to);
            if (!a || !b) {
                return;
            }
            var p = view.toScreen(a.x, a.y);
            var q = view.toScreen(b.x, b.y);
            ctx.moveTo(p.x, p.y);
            ctx.lineTo(q.x, q.y);
        });
        ctx.strokeStyle = color;
        ctx.lineWidth = widthPx;
        ctx.stroke();
    }

    strokeRoads(true, paint("--road"), 1.5);
    strokeRoads(false, paint("--closed"), 1.5);

    function strokePath(ids, color, widthPx) {
        if (!ids || ids.length < 2) {
            return;
        }
        ctx.beginPath();
        var started = false;
        ids.forEach(function (id) {
            var node = byId.get(id);
            if (!node) {
                return;
            }
            var p = view.toScreen(node.x, node.y);
            if (!started) {
                ctx.moveTo(p.x, p.y);
                started = true;
            } else {
                ctx.lineTo(p.x, p.y);
            }
        });
        ctx.strokeStyle = color;
        ctx.lineWidth = widthPx;
        ctx.stroke();
    }

    var both = data.comparison;
    if (both && both.ready) {
        var other = data.method === 1 ? both.nearest.path : both.twoOpt.path;
        strokePath(other, paint("--truck"), 1);
    }
    var truck = data.trucks.find(function (item) { return item.id === selectedTruck; });
    if (truck) {
        strokePath(truck.path, paint("--route"), 3);
    }

    if (n <= 3000) {
        nodes.forEach(function (node) {
            var p = view.toScreen(node.x, node.y);
            var depot = node.id === data.depot;
            var size = depot ? 10 : 6;
            ctx.fillStyle = depot ? paint("--depot") : paint("--node");
            ctx.fillRect(p.x - size / 2, p.y - size / 2, size, size);
        });
    } else if (byId.has(data.depot)) {
        var depotNode = byId.get(data.depot);
        var depotPoint = view.toScreen(depotNode.x, depotNode.y);
        ctx.fillStyle = paint("--depot");
        ctx.fillRect(depotPoint.x - 5, depotPoint.y - 5, 10, 10);
    }

    ctx.font = '10px "PT Mono", "Liberation Mono", Consolas, monospace';
    ctx.fillStyle = paint("--text");
    if (n <= 60) {
        nodes.forEach(function (node) {
            var p = view.toScreen(node.x, node.y);
            ctx.fillText(node.name, p.x + 7, p.y - 6);
        });
    } else if (n <= 200 && byId.has(data.depot)) {
        var depotLabel = byId.get(data.depot);
        var depotAt = view.toScreen(depotLabel.x, depotLabel.y);
        ctx.fillText(depotLabel.name, depotAt.x + 7, depotAt.y - 6);
    }

    data.trucks.forEach(function (item) {
        var from = byId.get(item.location);
        if (!from) {
            return;
        }
        var point = view.toScreen(from.x, from.y);
        if (item.toward >= 0 && item.edgeTime > 0) {
            var toward = byId.get(item.toward);
            if (toward) {
                var next = view.toScreen(toward.x, toward.y);
                var t = (item.edgeTime - item.edgeLeft) / item.edgeTime;
                point = {x: point.x + (next.x - point.x) * t, y: point.y + (next.y - point.y) * t};
            }
        }
        ctx.fillStyle = paint("--truck");
        ctx.strokeStyle = paint("--text");
        ctx.lineWidth = 1;
        ctx.fillRect(point.x - 5, point.y - 5, 10, 10);
        ctx.strokeRect(point.x - 5, point.y - 5, 10, 10);
        if (n <= 60) {
            ctx.fillStyle = paint("--text");
            ctx.fillText(String(item.id), point.x + 7, point.y + 4);
        }
    });
}

function segmentDistance2(px, py, ax, ay, bx, by) {
    var dx = bx - ax;
    var dy = by - ay;
    var len2 = dx * dx + dy * dy;
    var t = len2 === 0 ? 0 : ((px - ax) * dx + (py - ay) * dy) / len2;
    if (t < 0) {
        t = 0;
    } else if (t > 1) {
        t = 1;
    }
    var ex = px - (ax + t * dx);
    var ey = py - (ay + t * dy);
    return ex * ex + ey * ey;
}

function hitMap(event) {
    var rect = canvas.getBoundingClientRect();
    var x = event.clientX - rect.left;
    var y = event.clientY - rect.top;
    var view = viewOf();
    var byId = new Map();
    data.nodes.forEach(function (node) { byId.set(node.id, node); });
    var bestNode = null;
    var bestNodeD = Infinity;
    data.nodes.forEach(function (node) {
        var p = view.toScreen(node.x, node.y);
        var dx = p.x - x;
        var dy = p.y - y;
        var d = dx * dx + dy * dy;
        if (d < bestNodeD) {
            bestNodeD = d;
            bestNode = node;
        }
    });
    var bestRoad = null;
    var bestRoadD = Infinity;
    data.roads.forEach(function (road) {
        var a = byId.get(road.from);
        var b = byId.get(road.to);
        if (!a || !b) {
            return;
        }
        var p = view.toScreen(a.x, a.y);
        var q = view.toScreen(b.x, b.y);
        var d = segmentDistance2(x, y, p.x, p.y, q.x, q.y);
        if (d < bestRoadD) {
            bestRoadD = d;
            bestRoad = road;
        }
    });
    var nodeClose = bestNode && bestNodeD <= 14 * 14;
    var roadClose = bestRoad && bestRoadD <= 8 * 8;
    if (roadClose && (!nodeClose || bestRoadD < bestNodeD)) {
        return {kind: "road", road: bestRoad};
    }
    if (nodeClose) {
        return {kind: "node", node: bestNode};
    }
    return {kind: "none"};
}

async function fetchFirst(urls) {
    for (var i = 0; i < urls.length; i++) {
        try {
            var response = await fetch(urls[i]);
            if (response.ok) {
                return await response.text();
            }
        } catch (err) {
            /* try the next relative path */
        }
    }
    return null;
}

async function loadDemo() {
    if (!requireApi() || busy) {
        return;
    }
    var capacity = readCapacity();
    if (capacity === null) {
        return;
    }
    busy = true;
    stopPlay();
    setStatus("Loading the demo map.");
    try {
        var mapText = await fetchFirst(["./demo_map.txt", "../data/demo_map.txt"]);
        var ordersText = await fetchFirst(["./demo_orders.txt", "../data/demo_orders.txt"]);
        if (mapText === null || ordersText === null) {
            setStatus("The demo files could not be loaded.");
            return;
        }
        apply(api.loadDemo(mapText, ordersText, capacity));
    } finally {
        busy = false;
    }
}

function generateCity() {
    if (!requireApi() || busy) {
        return;
    }
    var seed = whole(document.getElementById("seed").value);
    var nodes = whole(document.getElementById("nodes").value);
    var orders = whole(document.getElementById("orders").value);
    var capacity = readCapacity();
    if (seed === null || seed < 0 || seed > 4294967295) {
        setStatus("Enter a seed that is a whole number.");
        return;
    }
    if (nodes === null) {
        setStatus("Enter a whole number of nodes.");
        return;
    }
    if (orders === null || orders < 0) {
        setStatus("Enter a whole number of orders.");
        return;
    }
    if (capacity === null) {
        return;
    }
    stopPlay();
    setStatus("Generating the city.");
    busy = true;
    window.setTimeout(function () {
        try {
            apply(api.generateCity(seed >>> 0, nodes, orders, capacity));
        } finally {
            busy = false;
        }
    }, 30);
}

function addTruck() {
    if (!requireMap()) {
        return;
    }
    var capacity = readCapacity();
    if (capacity === null) {
        return;
    }
    stopPlay();
    apply(api.addTruck(capacity));
}

function addOrder() {
    if (!requireMap()) {
        return;
    }
    var sender = document.getElementById("sender").value.trim();
    var recipient = document.getElementById("recipient").value.trim();
    var weight = whole(document.getElementById("weight").value);
    var priority = whole(document.getElementById("priority").value);
    var destination = whole(document.getElementById("destination").value);
    if (!sender || !recipient) {
        setStatus("Enter a sender and a recipient.");
        return;
    }
    if (weight === null) {
        setStatus("Enter a whole number for the weight.");
        return;
    }
    if (priority === null) {
        setStatus("Enter a whole number for the priority.");
        return;
    }
    if (destination === null) {
        setStatus("Enter a destination node id.");
        return;
    }
    stopPlay();
    apply(api.addOrder(sender, recipient, weight, priority, destination));
}

function openOrders() {
    document.getElementById("order-file").click();
}

function chosenMethod() {
    var box = document.getElementById("method");
    var value = box ? Number(box.value) : 0;
    return value === 1 ? 1 : 0;
}

function dispatchOrders() {
    if (!requireMap()) {
        return;
    }
    stopPlay();
    if (!apply(api.setMethod(chosenMethod()))) {
        return;
    }
    apply(api.dispatch());
}

function stepOnce() {
    if (!requireMap()) {
        return;
    }
    stopPlay();
    apply(api.step());
}

function resetSession() {
    if (!requireApi()) {
        return;
    }
    stopPlay();
    apply(api.reset());
}

function findOrder() {
    if (!requireMap()) {
        return;
    }
    var id = whole(document.getElementById("tracking").value);
    if (id === null) {
        setStatus("Enter a tracking id.");
        return;
    }
    var order = data.orders.find(function (item) { return item.id === id; });
    if (!order) {
        setStatus("No order has that tracking id.");
        return;
    }
    selectedOrder = id;
    tab = "packages";
    render();
    setStatus("Order " + id + " is " + order.state + ".");
}

function saveLog() {
    if (!data.ready) {
        setStatus("Load a map first.");
        return;
    }
    function field(value) {
        var text = String(value);
        if (/[",\n]/.test(text)) {
            return '"' + text.replace(/"/g, '""') + '"';
        }
        return text;
    }
    var lines = ["time,tracking_id,event,note"];
    data.log.forEach(function (entry) {
        lines.push([entry.time, entry.id, field(entry.event), field(entry.note)].join(","));
    });
    var blob = new Blob([lines.join("\n") + "\n"], {type: "text/csv"});
    var url = URL.createObjectURL(blob);
    var link = document.createElement("a");
    link.href = url;
    link.download = "log.csv";
    link.click();
    URL.revokeObjectURL(url);
    setStatus("Saved the log as log.csv.");
}

function dragX(splitter, panel, sign) {
    splitter.addEventListener("pointerdown", function (event) {
        if (window.matchMedia("(max-width: 640px)").matches) {
            return;
        }
        var startX = event.clientX;
        var startW = panel.getBoundingClientRect().width;
        splitter.setPointerCapture(event.pointerId);
        function move(ev) {
            var width = startW + sign * (ev.clientX - startX);
            panel.style.width = Math.max(140, Math.min(360, width)) + "px";
            draw();
        }
        function up() {
            splitter.removeEventListener("pointermove", move);
            splitter.removeEventListener("pointerup", up);
        }
        splitter.addEventListener("pointermove", move);
        splitter.addEventListener("pointerup", up);
    });
}

function dragY() {
    var splitter = document.getElementById("split-bottom");
    var sheet = document.getElementById("sheet-wrap");
    splitter.addEventListener("pointerdown", function (event) {
        if (window.matchMedia("(max-width: 640px)").matches) {
            return;
        }
        var startY = event.clientY;
        var startH = sheet.getBoundingClientRect().height;
        splitter.setPointerCapture(event.pointerId);
        function move(ev) {
            var height = startH - (ev.clientY - startY);
            sheet.style.height = Math.max(80, Math.min(420, height)) + "px";
            draw();
        }
        function up() {
            splitter.removeEventListener("pointermove", move);
            splitter.removeEventListener("pointerup", up);
        }
        splitter.addEventListener("pointermove", move);
        splitter.addEventListener("pointerup", up);
    });
}

document.getElementById("file-btn").addEventListener("click", function () {
    var menu = document.getElementById("menu-file");
    var open = menu.hidden;
    closeMenus();
    menu.hidden = !open;
    this.setAttribute("aria-expanded", open ? "true" : "false");
});
document.getElementById("view-btn").addEventListener("click", function () {
    var menu = document.getElementById("menu-view");
    var open = menu.hidden;
    closeMenus();
    menu.hidden = !open;
    this.setAttribute("aria-expanded", open ? "true" : "false");
});
document.getElementById("run-btn").addEventListener("click", function () {
    var menu = document.getElementById("menu-run");
    var open = menu.hidden;
    closeMenus();
    menu.hidden = !open;
    this.setAttribute("aria-expanded", open ? "true" : "false");
});
document.addEventListener("click", function (event) {
    if (!event.target.closest(".menu")) {
        closeMenus();
    }
});
document.querySelectorAll("[data-set-theme]").forEach(function (button) {
    button.addEventListener("click", function () {
        applyTheme(button.getAttribute("data-set-theme"), true);
        closeMenus();
    });
});
document.querySelectorAll("[data-action]").forEach(function (button) {
    button.addEventListener("click", function () {
        var action = button.getAttribute("data-action");
        closeMenus();
        if (action === "demo") {
            loadDemo();
        } else if (action === "orders") {
            openOrders();
        } else if (action === "dispatch") {
            dispatchOrders();
        } else if (action === "step") {
            stepOnce();
        } else if (action === "play") {
            togglePlay();
        } else if (action === "reset") {
            resetSession();
        }
    });
});

document.getElementById("demo").addEventListener("click", loadDemo);
document.getElementById("generate").addEventListener("click", generateCity);
document.getElementById("add-truck").addEventListener("click", addTruck);
document.getElementById("add-order").addEventListener("click", addOrder);
document.getElementById("open-orders").addEventListener("click", openOrders);
document.getElementById("dispatch").addEventListener("click", dispatchOrders);
document.getElementById("step").addEventListener("click", stepOnce);
document.getElementById("play").addEventListener("click", togglePlay);
document.getElementById("reset").addEventListener("click", resetSession);
document.getElementById("find").addEventListener("click", findOrder);
document.getElementById("save-log").addEventListener("click", saveLog);
document.getElementById("tracking").addEventListener("keydown", function (event) {
    if (event.key === "Enter") {
        findOrder();
    }
});
document.getElementById("speed").addEventListener("change", function () {
    if (playing) {
        startPlay();
    }
});
document.getElementById("order-file").addEventListener("change", function () {
    var file = this.files && this.files[0];
    this.value = "";
    if (!file) {
        return;
    }
    if (!requireMap()) {
        return;
    }
    var reader = new FileReader();
    reader.onload = function () {
        stopPlay();
        apply(api.loadOrders(String(reader.result)));
    };
    reader.onerror = function () {
        setStatus("The order file could not be read.");
    };
    reader.readAsText(file);
});

document.querySelectorAll(".tab").forEach(function (button) {
    button.addEventListener("click", function () {
        tab = button.getAttribute("data-tab");
        render();
    });
});
document.querySelectorAll("th").forEach(function (header) {
    header.addEventListener("click", function () {
        var table = header.closest("table").id.replace("table-", "");
        var key = header.getAttribute("data-key");
        var state = sortState[table];
        if (state.key === key) {
            state.dir = state.dir === "asc" ? "desc" : "asc";
        } else {
            state.key = key;
            state.dir = "asc";
        }
        render();
    });
});

canvas.addEventListener("click", function (event) {
    if (!data.ready || !api) {
        return;
    }
    var hit = hitMap(event);
    if (hit.kind === "road") {
        stopPlay();
        var open = !hit.road.open;
        var applied = apply(api.setRoad(hit.road.from, hit.road.to, open));
        if (applied) {
            var verb = open ? "Opened" : "Closed";
            setStatus(verb + " the road from " + nodeName(hit.road.from) + " to " + nodeName(hit.road.to) + ".");
        }
        return;
    }
    if (hit.kind === "node") {
        document.getElementById("destination").value = String(hit.node.id);
        setStatus("Destination is " + hit.node.name + ".");
    }
});

dragX(document.getElementById("split-left"), document.getElementById("side-left"), 1);
dragX(document.getElementById("split-right"), document.getElementById("side-right"), -1);
dragY();

if (typeof ResizeObserver === "function") {
    new ResizeObserver(draw).observe(canvas.parentElement);
} else {
    window.addEventListener("resize", draw);
}

applyTheme(document.documentElement.getAttribute("data-theme") || "light", false);
render();

if (typeof createDeliveryModule !== "function") {
    setStatus("The simulation module is missing from this folder.");
} else {
    setStatus("Loading the simulation.");
    Promise.resolve(createDeliveryModule()).then(function (mod) {
        api = mod;
        setStatus("Load a map first.");
    }).catch(function () {
        setStatus("The simulation module did not start.");
    });
}
