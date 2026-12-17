// pic page: clicking an image the browser has scaled down shows it at its
// actual size, and clicking again scales it back. pic.css does the sizing
// (#image[data-size="actual"]); this only flips the attribute, marks a
// scaled image with data-scaled for the zoom-in cursor, and keeps the
// clicked spot under the pointer. an image shown at its own size keeps
// the plain link to the file, as does everything without JS.

function toggleImageSize(e)
{
	const image = document.getElementById("image");
	if(!image) return false;
	const actual = image.dataset.size === "actual";
	if(!actual && !image.hasAttribute("data-scaled")) return false;

	// where the click landed, as a share of the image, and where on screen
	const before = image.getBoundingClientRect();
	const x = e ? e.clientX : before.left + before.width / 2;
	const y = e ? e.clientY : Math.max(before.top, 0);
	const fx = (x - before.left) / before.width;
	const fy = (y - before.top) / before.height;

	if(actual) {
		delete image.dataset.size;
	} else {
		image.dataset.size = "actual";
	}

	const after = image.getBoundingClientRect();
	window.scrollBy(0, after.top + fy * after.height - y);
	const box = image.closest("div");
	if(box) box.scrollLeft += after.left + fx * after.width - x;
	markScaled(image);
	return true;
}

function markScaled(image)
{
	const scaled = image.dataset.size !== "actual"
		&& image.naturalWidth > 0
		&& image.clientWidth < image.naturalWidth;
	image.toggleAttribute("data-scaled", scaled);
}

document.addEventListener("DOMContentLoaded", function() {
	const image = document.getElementById("image");
	if(!image) return;

	new ResizeObserver(function() { markScaled(image); }).observe(image);
	image.addEventListener("load", function() { markScaled(image); });
	markScaled(image);

	image.addEventListener("click", function(e) {
		if(e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
		if(toggleImageSize(e)) e.preventDefault();
	});
});
