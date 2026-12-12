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

let maxxerMap;

(function () {
	const TILES = "/offensive/map/tiles/world.pmtiles";
	// how far past the extract's deepest zoom the map may stretch its tiles.
	// locations are stored to 0.1 degree, so there is little to see past it.
	const OVERZOOM = 3;
	// protomaps-leaflet theme: "light" is the colored one (blue water, green
	// parks); "white" and "grayscale" are quieter.
	const FLAVOR = "light";

	// the deepest zoom the extract has data for, from byte 101 of its PMTiles
	// v3 header, so a shallower or deeper extract needs no code change.
	function dataZoom() {
		return fetch(TILES, { headers: { Range: "bytes=0-126" } })
			.then(function (r) {
				return r.arrayBuffer();
			})
			.then(function (b) {
				return new Uint8Array(b)[101] || 8;
			})
			.catch(function () {
				return 8;
			});
	}

	function pinIcon(self) {
		return L.divIcon({
			className: "mappin" + (self ? " self" : ""),
			iconSize: self ? [18, 18] : [14, 14],
		});
	}

	function clusterIcon(cluster) {
		const n = cluster.getChildCount();
		const size = Math.round(22 + Math.min(18, Math.sqrt(n) * 4));
		return L.divIcon({
			className: "mapcluster",
			html: String(n),
			iconSize: [size, size],
		});
	}

	// the handle under the map: drag it, or focus it and press the up and
	// down arrows, to trade map height for list height. the two always add
	// up to what they started as, so more map means less list and back.
	// the choice is kept per browser (localStorage), since it depends on
	// the screen.
	const SPLIT_KEY = "maxxermap-split";
	const MIN_MAP = 120;
	const MIN_LIST = 90;

	function split(el, map) {
		const handle = el.parentElement.querySelector(".mapsplit");
		const layout = el.closest(".maplayout");
		const list = layout.querySelector(".maxxerlist ol");
		if (!handle || !list) return;
		handle.hidden = false;

		// the default split, from the stylesheet
		const total = el.offsetHeight + parseFloat(getComputedStyle(list).maxHeight);

		function set(mapHeight, save) {
			const h = Math.round(Math.min(total - MIN_LIST, Math.max(MIN_MAP, mapHeight)));
			layout.style.setProperty("--map-height", h + "px");
			layout.style.setProperty("--list-height", total - h + "px");
			layout.setAttribute("data-split", "");
			handle.setAttribute("aria-valuenow", Math.round((h / total) * 100));
			map.invalidateSize();
			if (save) {
				try {
					localStorage.setItem(SPLIT_KEY, h / total);
				} catch (e) {}
			}
		}

		let saved = null;
		try {
			saved = parseFloat(localStorage.getItem(SPLIT_KEY));
		} catch (e) {}
		if (saved > 0 && saved < 1) {
			set(saved * total, false);
		} else {
			handle.setAttribute("aria-valuenow", Math.round((el.offsetHeight / total) * 100));
		}

		handle.addEventListener("pointerdown", function (e) {
			if (e.button !== 0) return;
			e.preventDefault();
			const startY = e.clientY;
			const startHeight = el.offsetHeight;
			handle.setPointerCapture(e.pointerId);
			handle.setAttribute("data-dragging", "");

			function move(e) {
				set(startHeight + e.clientY - startY, false);
			}
			function up(e) {
				handle.removeEventListener("pointermove", move);
				handle.removeEventListener("pointerup", up);
				handle.removeEventListener("pointercancel", up);
				handle.removeAttribute("data-dragging");
				set(el.offsetHeight, true);
			}
			handle.addEventListener("pointermove", move);
			handle.addEventListener("pointerup", up);
			handle.addEventListener("pointercancel", up);
		});

		handle.addEventListener("keydown", function (e) {
			const step = { ArrowUp: -24, ArrowDown: 24 }[e.key];
			if (!step) return;
			e.preventDefault();
			set(el.offsetHeight + step, true);
		});
	}

	function makeMap(el) {
		const map = L.map(el, {
			worldCopyJump: true,
			minZoom: 1,
			// until the header says otherwise; markercluster needs one now
			maxZoom: 8 + OVERZOOM,
			zoomSnap: 0.5,
		}).setView([35, -40], 2);
		map.attributionControl.setPrefix(false);
		split(el, map);
		dataZoom().then(function (z) {
			map.setMaxZoom(z + OVERZOOM);
			protomapsL
				.leafletLayer({
					url: TILES,
					flavor: FLAVOR,
					lang: "en",
					maxDataZoom: z,
					attribution:
						'<a href="https://openstreetmap.org/copyright">© OpenStreetMap</a> · <a href="https://protomaps.com">Protomaps</a>',
				})
				.addTo(map);
		});

		return map;
	}

	// view mode: a pin per row of the server-rendered list beside the map
	function view(el) {
		const map = makeMap(el);
		const root = el.closest(".maxxermap");
		const rows = Array.from(root.querySelectorAll(".maxxerlist ol li"));
		const markers = {};
		const popup = L.popup({ maxWidth: 300 });
		const cluster = L.markerClusterGroup({
			showCoverageOnHover: false,
			maxClusterRadius: 36,
			iconCreateFunction: clusterIcon,
		});

		function current(row) {
			rows.forEach(function (r) {
				r.removeAttribute("aria-current");
			});
			if (row) {
				row.setAttribute("aria-current", "true");
				// scroll the list, not the page: scrollIntoView() moves every
				// scrolling ancestor, which yanked the page back down to the
				// list right after a click had scrolled up to the map
				const list = row.parentElement.getBoundingClientRect();
				const r = row.getBoundingClientRect();
				if (r.top < list.top)
					row.parentElement.scrollTop -= list.top - r.top;
				else if (r.bottom > list.bottom)
					row.parentElement.scrollTop += r.bottom - list.bottom;
			}
		}

		function show(marker, row) {
			fetch(
				"/offensive/map/get_userinfo.php?user=" +
					encodeURIComponent(row.dataset.userid),
				{ credentials: "same-origin" },
			)
				.then(function (r) {
					return r.text();
				})
				.then(function (html) {
					popup
						.setLatLng(marker.getLatLng())
						.setContent(html)
						.openOn(map);
					current(row);
				});
		}

		function focus(userid) {
			const m = markers[userid];
			if (!m) return;
			if (m.self) {
				map.setView(m.marker.getLatLng(), Math.max(map.getZoom(), 6));
				show(m.marker, m.row);
			} else {
				cluster.zoomToShowLayer(m.marker, function () {
					show(m.marker, m.row);
				});
			}
		}

		rows.forEach(function (row) {
			const self = row.hasAttribute("data-self");
			const link = row.querySelector("a");
			const marker = L.marker(
				[parseFloat(row.dataset.lat), parseFloat(row.dataset.lon)],
				{
					icon: pinIcon(self),
					title: link.textContent,
				},
			);
			marker.on("click", function () {
				show(marker, row);
			});
			markers[row.dataset.userid] = {
				marker: marker,
				row: row,
				self: self,
			};
			// your own pin never hides in a cluster
			if (self) marker.setZIndexOffset(1000).addTo(map);
			else cluster.addLayer(marker);

			// a plain click shows them on the map, whose popup links the
			// profile. a modified click still opens the profile.
			link.addEventListener("click", function (e) {
				if (
					e.button ||
					e.metaKey ||
					e.ctrlKey ||
					e.shiftKey ||
					e.altKey
				)
					return;
				e.preventDefault();
				// bring the map back into view if the page has scrolled past it
				if (el.getBoundingClientRect().top < 0) {
					el.scrollIntoView({ behavior: "smooth", block: "start" });
				}
				focus(row.dataset.userid);
			});
			row.addEventListener("mouseenter", function () {
				const icon = marker.getElement();
				if (icon) icon.classList.add("highlight");
			});
			row.addEventListener("mouseleave", function () {
				const icon = marker.getElement();
				if (icon) icon.classList.remove("highlight");
			});
		});
		map.addLayer(cluster);
		popup.on("remove", function () {
			current(null);
		});

		const filter = root.querySelector(".maxxerlist input[type=search]");
		const inView = root.querySelector(".maxxerlist input[type=checkbox]");
		const nobody = root.querySelector(".maxxerlist ol + p");

		// the map's view, in any of the world copies worldCopyJump scrolls
		// through: near the date line its bounds run past ±180
		function visible(latlng) {
			const b = map.getBounds();
			return [0, -360, 360].some(function (shift) {
				return b.contains([latlng.lat, latlng.lng + shift]);
			});
		}

		// a row shows if it matches the name filter and, unless that's
		// unticked, its pin is inside the map's view. either way it's marked
		// with whether its pin is in view.
		function applyFilters() {
			const q = filter.value.trim().toLowerCase();
			let shown = 0;
			rows.forEach(function (row) {
				const name = row.querySelector("a").textContent.toLowerCase();
				const seen = visible(markers[row.dataset.userid].marker.getLatLng());
				// styles/map.css bullets these when the filter is off
				row.toggleAttribute("data-in-view", seen);
				row.hidden =
					(q !== "" && name.indexOf(q) < 0) || (inView.checked && !seen);
				if (!row.hidden) shown++;
			});
			nobody.hidden = shown > 0;
		}

		filter.hidden = false;
		inView.parentElement.hidden = false;
		filter.addEventListener("input", applyFilters);
		inView.addEventListener("change", applyFilters);
		map.on("moveend", applyFilters);
		map.whenReady(applyFilters);

		// get_userinfo.php's posse and referrer links call this
		return { posseClick: focus };
	}

	// edit mode: place, drag or locate your pin, then save with the form
	function edit(el) {
		const map = makeMap(el);
		const form = document.querySelector("form.mapstatus");
		const save = document.getElementById("map_save");
		let mine = null;

		function place(latlng) {
			form.elements.lat.value = latlng.lat;
			form.elements.long.value = latlng.lng;
			save.disabled = false;
			if (mine) {
				mine.setLatLng(latlng);
				return;
			}
			mine = L.marker(latlng, {
				icon: pinIcon(true),
				draggable: true,
				autoPan: true,
			}).addTo(map);
			mine.on("dragend", function () {
				place(mine.getLatLng());
			});
		}

		// the rows other than yours, for context
		document
			.querySelectorAll(".maxxerlist ol li:not([data-self])")
			.forEach(function (row) {
				L.marker(
					[parseFloat(row.dataset.lat), parseFloat(row.dataset.lon)],
					{
						icon: pinIcon(false),
						interactive: false,
					},
				).addTo(map);
			});

		if (form.elements.lat.value !== "") {
			place(
				L.latLng(
					parseFloat(form.elements.lat.value),
					parseFloat(form.elements.long.value),
				),
			);
			save.disabled = true;
			map.setView(mine.getLatLng(), 6);
		}

		map.on("click", function (e) {
			place(e.latlng);
		});

		const locate = document.getElementById("map_locate");
		const said = form.querySelector("output");
		// why the browser said no. it reports little beyond the code: a denial
		// from a site setting, a browser privacy setting or the OS all look the
		// same.
		const WHY = {
			1: "your browser said no. allow location for this site (or for the browser, in your OS settings) and try again, or just click the map.",
			2: "unable to access your location. click the map instead.",
			3: "that took too long. try again, or click the map.",
		};
		if (navigator.geolocation) {
			locate.hidden = false;
			locate.addEventListener("click", function () {
				locate.disabled = true;
				said.value = "finding you...";
				// it's saved to 0.1 degree, so a rough fix (wifi, IP) is
				// plenty and a recent one will do
				navigator.geolocation.getCurrentPosition(
					function (pos) {
						const latlng = L.latLng(
							pos.coords.latitude,
							pos.coords.longitude,
						);
						locate.disabled = false;
						said.value = "";
						place(latlng);
						map.setView(latlng, 8);
					},
					function (err) {
						locate.disabled = false;
						said.value = WHY[err.code] || err.message;
					},
					{
						enableHighAccuracy: false,
						maximumAge: 600000,
						timeout: 15000,
					},
				);
			});
		}
		return { posseClick: function () {} };
	}

	document.addEventListener("DOMContentLoaded", function () {
		const el = document.getElementById("map");
		maxxerMap = el.hasAttribute("data-edit") ? edit(el) : view(el);
	});
})();
