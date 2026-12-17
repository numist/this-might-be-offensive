// pic page: when the image runs past the screen (a tall image down the
// page, a wide one sideways in its box), a small map in the bottom right
// corner (above the bar on phones) shows the image as a rectangle and the
// screen as an outline over it, moving as either scrolls. it shows for a
// couple of seconds when the page opens, then again while scrolling, and
// fades out shortly after scrolling stops. the screen outline is a fixed width, and the
// image is drawn at the same scale; a map longer than MAX shows a window
// around the screen, faded at the cut edges. pic.css styles it and hides
// the CSS scroll arrows while it's there, so without JS the arrows remain.

document.addEventListener("DOMContentLoaded", function() {
	const SCREEN_WIDTH = 24; // px, the screen outline's width
	const MAX = 150;         // px, the longest the map gets
	const FADE = 12;         // px, the fade at a cut edge
	const FIRST_LOOK = 2000; // ms shown when the page opens
	const LINGER = 600;      // ms shown after scrolling stops

	const image = document.getElementById("image");
	const heading = document.getElementById("heading");
	if(!image || !heading) return;
	const box = image.closest("div");
	const phone = window.matchMedia("(width < 800px)");
	let hideTimer = null;

	const map = document.createElement("div");
	map.id = "imageMap";
	map.setAttribute("aria-hidden", "true");
	const picture = document.createElement("div");
	const screen = document.createElement("div");
	map.append(picture, screen);

	function place(el, x, y, w, h) {
		el.style.left = x + "px";
		el.style.top = y + "px";
		el.style.width = w + "px";
		el.style.height = h + "px";
	}

	// the longest a run of [start, end) gets is MAX: keep the part around
	// the screen's [s0, s1), and say whether it was cut
	function windowAround(start, end, s0, s1) {
		if(end - start <= MAX) return [start, end, false];
		const from = Math.max(start, Math.min((s0 + s1) / 2 - MAX / 2, end - MAX));
		return [from, from + MAX, true];
	}

	function update() {
		const r = image.getBoundingClientRect();
		// the part of the screen not under the phone bar
		const bottom = phone.matches ? heading.getBoundingClientRect().top : document.documentElement.clientHeight;
		const right = document.documentElement.clientWidth;
		const runs = r.height > bottom + 1 || box.scrollWidth > box.clientWidth + 1;
		const showing = r.bottom > 0 && r.top < bottom;
		if(!runs || !showing || !image.naturalWidth) {
			map.remove();
			return;
		}

		const s = SCREEN_WIDTH / right;
		const ix = r.left * s, iy = r.top * s, iw = r.width * s, ih = r.height * s;
		const sw = SCREEN_WIDTH, sh = Math.max(3, bottom * s);
		const [x0, x1, cutX] = windowAround(Math.min(ix, 0), Math.max(ix + iw, sw), 0, sw);
		const [y0, y1, cutY] = windowAround(Math.min(iy, 0), Math.max(iy + ih, sh), 0, sh);

		map.style.width = (x1 - x0) + "px";
		map.style.height = (y1 - y0) + "px";
		const masks = [];
		if(cutY) masks.push(`linear-gradient(to bottom, transparent, #000 ${FADE}px, #000 calc(100% - ${FADE}px), transparent)`);
		if(cutX) masks.push(`linear-gradient(to right, transparent, #000 ${FADE}px, #000 calc(100% - ${FADE}px), transparent)`);
		map.style.maskImage = masks.length ? masks.join(", ") : "";
		place(picture, ix - x0, iy - y0, iw, ih);
		place(screen, -x0, -y0, sw, sh);
		map.style.bottom = phone.matches ? `calc(${window.innerHeight - bottom}px + var(--spacing-sm))` : "";
		if(!map.isConnected) document.body.append(map);
	}

	function show(ms) {
		map.dataset.visible = "";
		clearTimeout(hideTimer);
		hideTimer = setTimeout(function() { delete map.dataset.visible; }, ms);
	}

	function scrolled() {
		show(LINGER);
		schedule();
	}

	let pending = false;
	function schedule() {
		if(pending) return;
		pending = true;
		requestAnimationFrame(function() {
			pending = false;
			update();
		});
	}

	window.addEventListener("scroll", scrolled, { passive: true });
	window.addEventListener("resize", schedule);
	box.addEventListener("scroll", scrolled, { passive: true });
	image.addEventListener("load", schedule);
	phone.addEventListener("change", schedule);
	// the actual size toggle (imagezoom.js) changes the image's size
	new ResizeObserver(schedule).observe(image);
	show(FIRST_LOOK);
	schedule();
});
