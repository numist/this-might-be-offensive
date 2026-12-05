// suggestions for the find user box on the search page. as you type, it asks
// offensive/ui/usernames.php for matching names and puts them in the input's
// datalist, so the browser shows them. without javascript the box still
// works, just without suggestions.
(function() {
	const MIN_LENGTH = 2;
	const DELAY_MS = 150;

	function init() {
		const input = document.querySelector("input[name=finduser][list]");
		const list = input && document.getElementById(input.getAttribute("list"));
		if(!list) {
			return;
		}

		let timer = null;
		let controller = null;
		let lastQuery = null;

		function fill(names) {
			list.replaceChildren(...names.map(function(name) {
				const option = document.createElement("option");
				option.value = name;
				return option;
			}));
		}

		function lookup() {
			const q = input.value.trim();
			if(q === lastQuery) {
				return;
			}
			lastQuery = q;
			if(controller) {
				controller.abort();
			}
			if(q.length < MIN_LENGTH) {
				fill([]);
				return;
			}
			controller = new AbortController();
			fetch("/offensive/ui/usernames.php?q=" + encodeURIComponent(q), {
				credentials: "same-origin",
				signal: controller.signal
			}).then(function(response) {
				return response.ok ? response.json() : [];
			}).then(fill).catch(function() {
				// aborted by a newer query, or offline: keep what's shown
			});
		}

		input.addEventListener("input", function() {
			clearTimeout(timer);
			timer = setTimeout(lookup, DELAY_MS);
		});
	}

	if(document.readyState == "loading") {
		document.addEventListener("DOMContentLoaded", init);
	} else {
		init();
	}
})();
