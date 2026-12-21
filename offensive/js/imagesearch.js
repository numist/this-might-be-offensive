// while the file search's "image content" tab waits for its results (a
// second or more), say so on the tab. the browser keeps showing the old page
// until the new one starts to arrive, so without this nothing shows that the
// search is running. without javascript the tab works the same, just without
// the message.
(function() {
	const BUSY_LABEL = "searching…";

	document.addEventListener("click", function(e) {
		const tab = e.target.closest("a[data-image-search]");
		// a click that opens the tab somewhere else leaves this page as it is
		if(!tab || e.defaultPrevented || e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) {
			return;
		}
		tab.dataset.label = tab.textContent;
		tab.textContent = BUSY_LABEL;
		tab.setAttribute("aria-busy", "true");
	});

	// a page restored from the back/forward cache shows the tab as it was
	// left; put its label back
	window.addEventListener("pageshow", function() {
		for(const tab of document.querySelectorAll("a[data-image-search][aria-busy=true]")) {
			tab.textContent = tab.dataset.label;
			delete tab.dataset.label;
			tab.removeAttribute("aria-busy");
		}
	});
})();
