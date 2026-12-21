// while a file search with "search image content" on waits for its results
// (a second or more), say so on its button. the browser keeps showing this
// page until the results arrive, so without this nothing on the page shows
// that the search is running. without javascript the search works the
// same, just without the message.
(function() {
	const BUSY_LABEL = "searching…";

	document.addEventListener("submit", function(e) {
		const form = e.target;
		const images = form.querySelector("input[name=images][type=checkbox]");
		if(!images || !images.checked) {
			return;
		}
		const button = form.querySelector("input[type=submit]");
		if(!button) {
			return;
		}
		button.dataset.label = button.value;
		button.value = BUSY_LABEL;
		form.setAttribute("aria-busy", "true");
	});

	// a page restored from the back/forward cache shows the button as it
	// was left; put its label back
	window.addEventListener("pageshow", function() {
		for(const form of document.querySelectorAll("form[aria-busy=true]")) {
			const button = form.querySelector("input[type=submit][data-label]");
			if(button) {
				button.value = button.dataset.label;
				delete button.dataset.label;
			}
			form.removeAttribute("aria-busy");
		}
	});
})();
