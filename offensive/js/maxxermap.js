/*
 * the maxxer world map: Leaflet over a self-hosted Protomaps basemap.
 *
 * the basemap is one PMTiles file at TILES (see DEPLOYING, "Map tiles"),
 * read with HTTP range requests, so nothing loads from a third party. pins
 * are CSS dots (.mappin in styles/map.css), clustered with
 * Leaflet.markercluster.
 *
 * view mode: every maxxer seen in the last year, with a name list under the
 * map. edit mode (?c=map&action=edit): click to place yourself, click your
 * pin to remove it.
 */

var maxxerMap;

(function() {
	var TILES = "/offensive/map/tiles/world.pmtiles";
	// how far past the extract's deepest zoom the map may stretch its tiles.
	// locations are stored to 0.1 degree, so there is little to see past it.
	var OVERZOOM = 3;
	// protomaps-leaflet theme: "light" is the colored one (blue water, green
	// parks); "white" and "grayscale" are quieter.
	var FLAVOR = "light";

	// the deepest zoom the extract has data for, from byte 101 of its PMTiles
	// v3 header, so a shallower or deeper extract needs no code change.
	function dataZoom() {
		return fetch(TILES, { headers: { Range: "bytes=0-126" } })
			.then(function(r) { return r.arrayBuffer(); })
			.then(function(b) { return new Uint8Array(b)[101] || 8; })
			.catch(function() { return 8; });
	}

	function pinIcon(self) {
		return L.divIcon({
			className: "mappin" + (self ? " self" : ""),
			iconSize: self ? [18, 18] : [14, 14]
		});
	}

	function clusterIcon(cluster) {
		var n = cluster.getChildCount();
		var size = Math.round(22 + Math.min(18, Math.sqrt(n) * 4));
		return L.divIcon({
			className: "mapcluster",
			html: String(n),
			iconSize: [size, size]
		});
	}

	function getJSON(url) {
		return fetch(url, { credentials: "same-origin" }).then(function(r) {
			if(!r.ok) throw new Error(url + ": " + r.status);
			return r.json();
		});
	}

	function post(url, fields) {
		var body = new URLSearchParams(fields);
		body.set("csrf", mapCsrf);
		return fetch(url, { method: "POST", body: body, credentials: "same-origin" });
	}

	function makeMap(el) {
		var map = L.map(el, {
			worldCopyJump: true,
			minZoom: 1,
			// until the header says otherwise; markercluster needs one now
			maxZoom: 8 + OVERZOOM,
			zoomSnap: 0.5
		}).setView([35, -40], 2);
		map.attributionControl.setPrefix(false);
		dataZoom().then(function(z) {
			map.setMaxZoom(z + OVERZOOM);
			protomapsL.leafletLayer({
				url: TILES,
				flavor: FLAVOR,
				lang: "en",
				maxDataZoom: z,
				attribution: '<a href="https://openstreetmap.org/copyright">© OpenStreetMap</a> · <a href="https://protomaps.com">Protomaps</a>'
			}).addTo(map);
		});

		// the add/edit link, as a control in the corner like before
		var edit = document.getElementById("map_edit");
		if(edit) {
			var Control = L.Control.extend({
				onAdd: function() { return edit; }
			});
			new Control({ position: "bottomleft" }).addTo(map);
		}
		return map;
	}

	function view(el) {
		var map = makeMap(el);
		var markers = {};
		var popup = L.popup({ maxWidth: 300 });
		var cluster = L.markerClusterGroup({
			showCoverageOnHover: false,
			maxClusterRadius: 36,
			iconCreateFunction: clusterIcon
		});

		function show(marker) {
			fetch("/offensive/map/get_userinfo.php?user=" + encodeURIComponent(marker.options.userid), { credentials: "same-origin" })
				.then(function(r) { return r.text(); })
				.then(function(html) {
					popup.setLatLng(marker.getLatLng()).setContent(html).openOn(map);
				});
		}

		function focus(userid) {
			var marker = markers[userid];
			if(!marker) return;
			cluster.zoomToShowLayer(marker, function() { show(marker); });
		}

		getJSON("/offensive/map/get_coordinates.php").then(function(data) {
			var sidebar = document.getElementById("sidebar");
			sidebar.replaceChildren();
			data.markers.forEach(function(m) {
				var marker = L.marker([parseFloat(m.lat), parseFloat(m.lon)], {
					icon: pinIcon(false),
					title: m.user,
					userid: m.userid
				});
				marker.on("click", function() { show(marker); });
				markers[m.userid] = marker;
				cluster.addLayer(marker);

				// get_coordinates.php html-escapes the name already
				var a = document.createElement("a");
				a.href = "#map";
				a.innerHTML = m.user;
				a.addEventListener("click", function(e) {
					e.preventDefault();
					focus(m.userid);
				});
				sidebar.append(a, " ");
			});
			map.addLayer(cluster);
		});

		// get_userinfo.php's posse and referrer links call this
		return { posseClick: focus };
	}

	function edit(el) {
		var map = makeMap(el);
		var mine = null;

		function place(latlng) {
			if(mine) {
				mine.setLatLng(latlng);
				return;
			}
			mine = L.marker(latlng, { icon: pinIcon(true) }).addTo(map);
			mine.on("click", function() {
				map.removeLayer(mine);
				mine = null;
				post("/offensive/map/user_delete.php", {});
			});
		}

		function save(latlng) {
			place(latlng);
			post("/offensive/map/user_add.php", { lat: latlng.lat, long: latlng.lng });
		}

		getJSON("/offensive/map/get_coordinate.php").then(function(data) {
			data.markers.forEach(function(m) {
				place([parseFloat(m.lat), parseFloat(m.lon)]);
			});
			if(mine) map.setView(mine.getLatLng(), 6);
		});

		map.on("click", function(e) { save(e.latlng); });

		var locate = document.getElementById("map_locate");
		if(locate && navigator.geolocation) {
			locate.hidden = false;
			locate.addEventListener("click", function() {
				navigator.geolocation.getCurrentPosition(function(pos) {
					var latlng = L.latLng(pos.coords.latitude, pos.coords.longitude);
					save(latlng);
					map.setView(latlng, 8);
				});
			});
		}
		return { posseClick: function() {} };
	}

	document.addEventListener("DOMContentLoaded", function() {
		var el = document.getElementById("map");
		maxxerMap = mapEdit ? edit(el) : view(el);
	});
})();
