// pic page: pic.css draws the map of an image that runs past the screen
// (#imageMap) and moves it as the page or the image's box scrolls. this
// only says when it shows: for a couple of seconds when the page opens,
// then while scrolling, fading out shortly after scrolling stops. a
// browser that can't move the map (no scroll-driven animations) gets only
// the first look, while the map is still right.

document.addEventListener("DOMContentLoaded", function() {
	const FIRST_LOOK = 2000; // ms shown when the page opens
	const LINGER = 600;      // ms shown after scrolling stops

	const map = document.getElementById("imageMap");
	const image = document.getElementById("image");
	if(!map || !image) return;
	const box = image.closest("div");
	let hideTimer = null;

	function show(ms) {
		map.dataset.visible = "";
		clearTimeout(hideTimer);
		hideTimer = setTimeout(function() { delete map.dataset.visible; }, ms);
	}

	show(FIRST_LOOK);
	if(!CSS.supports("animation-timeline: scroll()")) return;
	// capture: the box scrolling sideways doesn't bubble up to the document
	document.addEventListener("scroll", function(event) {
		if(event.target === document || event.target === box) show(LINGER);
	}, { capture: true, passive: true });
});
