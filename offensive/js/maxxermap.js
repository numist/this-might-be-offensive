/*
 * the maxxer world map: Leaflet over a self-hosted Protomaps basemap.
 *
 * the basemap is one PMTiles file at TILES (see DEPLOYING, "Map tiles"),
 * read with HTTP range requests, so nothing loads from a third party. pins
 * are CSS dots (.mappin in styles/map.css), clustered with
 * Leaflet.markercluster.
 *
 * view mode: every maxxer seen in the last year, one pin per row of the
 * list offensive/content/map.inc renders beside the map. edit mode
 * (?c=map&action=edit): click, drag or locate your pin, then the page's form
 * posts it to user_add.php.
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

		return map;
	}

	// view mode: a pin per row of the server-rendered list beside the map
	function view(el) {
		var map = makeMap(el);
		var root = el.closest(".maxxermap");
		var rows = Array.from(root.querySelectorAll(".maxxerlist li"));
		var markers = {};
		var popup = L.popup({ maxWidth: 300 });
		var cluster = L.markerClusterGroup({
			showCoverageOnHover: false,
			maxClusterRadius: 36,
			iconCreateFunction: clusterIcon
		});

		function current(row) {
			rows.forEach(function(r) { r.removeAttribute("aria-current"); });
			if(row) {
				row.setAttribute("aria-current", "true");
				// scroll the list, not the page: scrollIntoView() moves every
				// scrolling ancestor, which yanked the page back down to the
				// list right after a click had scrolled up to the map
				var list = row.parentElement.getBoundingClientRect();
				var r = row.getBoundingClientRect();
				if(r.top < list.top) row.parentElement.scrollTop -= list.top - r.top;
				else if(r.bottom > list.bottom) row.parentElement.scrollTop += r.bottom - list.bottom;
			}
		}

		function show(marker, row) {
			fetch("/offensive/map/get_userinfo.php?user=" + encodeURIComponent(row.dataset.userid), { credentials: "same-origin" })
				.then(function(r) { return r.text(); })
				.then(function(html) {
					popup.setLatLng(marker.getLatLng()).setContent(html).openOn(map);
					current(row);
				});
		}

		function focus(userid) {
			var m = markers[userid];
			if(!m) return;
			if(m.self) {
				map.setView(m.marker.getLatLng(), Math.max(map.getZoom(), 6));
				show(m.marker, m.row);
			} else {
				cluster.zoomToShowLayer(m.marker, function() { show(m.marker, m.row); });
			}
		}

		rows.forEach(function(row) {
			var self = row.hasAttribute("data-self");
			var link = row.querySelector("a");
			var marker = L.marker([parseFloat(row.dataset.lat), parseFloat(row.dataset.lon)], {
				icon: pinIcon(self),
				title: link.textContent
			});
			marker.on("click", function() { show(marker, row); });
			markers[row.dataset.userid] = { marker: marker, row: row, self: self };
			// your own pin never hides in a cluster
			if(self) marker.setZIndexOffset(1000).addTo(map);
			else cluster.addLayer(marker);

			// a plain click shows them on the map, whose popup links the
			// profile. a modified click still opens the profile.
			link.addEventListener("click", function(e) {
				if(e.button || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
				e.preventDefault();
				// bring the map back into view if the page has scrolled past it
				if(el.getBoundingClientRect().top < 0) {
					el.scrollIntoView({ behavior: "smooth", block: "start" });
				}
				focus(row.dataset.userid);
			});
			row.addEventListener("mouseenter", function() {
				var icon = marker.getElement();
				if(icon) icon.classList.add("highlight");
			});
			row.addEventListener("mouseleave", function() {
				var icon = marker.getElement();
				if(icon) icon.classList.remove("highlight");
			});
		});
		map.addLayer(cluster);
		popup.on("remove", function() { current(null); });

		var filter = root.querySelector(".maxxerlist input[type=search]");
		filter.hidden = false;
		filter.addEventListener("input", function() {
			var q = filter.value.trim().toLowerCase();
			rows.forEach(function(row) {
				row.hidden = q !== "" && row.querySelector("a").textContent.toLowerCase().indexOf(q) < 0;
			});
		});

		// get_userinfo.php's posse and referrer links call this
		return { posseClick: focus };
	}

	// edit mode: place, drag or locate your pin, then save with the form
	function edit(el) {
		var map = makeMap(el);
		var form = document.querySelector("form.mapstatus");
		var save = document.getElementById("map_save");
		var mine = null;

		function place(latlng) {
			form.elements.lat.value = latlng.lat;
			form.elements.long.value = latlng.lng;
			save.disabled = false;
			if(mine) {
				mine.setLatLng(latlng);
				return;
			}
			mine = L.marker(latlng, { icon: pinIcon(true), draggable: true, autoPan: true }).addTo(map);
			mine.on("dragend", function() { place(mine.getLatLng()); });
		}

		// the rows other than yours, for context
		document.querySelectorAll(".maxxerlist li:not([data-self])").forEach(function(row) {
			L.marker([parseFloat(row.dataset.lat), parseFloat(row.dataset.lon)], {
				icon: pinIcon(false),
				interactive: false
			}).addTo(map);
		});

		if(form.elements.lat.value !== "") {
			place(L.latLng(parseFloat(form.elements.lat.value), parseFloat(form.elements.long.value)));
			save.disabled = true;
			map.setView(mine.getLatLng(), 6);
		}

		map.on("click", function(e) { place(e.latlng); });

		var locate = document.getElementById("map_locate");
		if(navigator.geolocation) {
			locate.hidden = false;
			locate.addEventListener("click", function() {
				navigator.geolocation.getCurrentPosition(function(pos) {
					var latlng = L.latLng(pos.coords.latitude, pos.coords.longitude);
					place(latlng);
					map.setView(latlng, 8);
				});
			});
		}
		return { posseClick: function() {} };
	}

	document.addEventListener("DOMContentLoaded", function() {
		var el = document.getElementById("map");
		maxxerMap = el.hasAttribute("data-edit") ? edit(el) : view(el);
	});
})();
