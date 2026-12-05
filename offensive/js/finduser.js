// suggestions for the find user box on the search page. as you type, it asks
// offensive/ui/usernames.php for matching names and lists them under the box,
// styled like an open select (styles/forms.css). arrow keys move through the
// list, enter or a click picks a name and finds that user, escape closes it.
// without javascript the box works the same, just without suggestions.
(function() {
	const MIN_LENGTH = 2;
	const DELAY_MS = 150;

	function init() {
		const list = document.getElementById("finduser-names");
		const input = list && list.parentElement.querySelector("input[name=finduser]");
		if(!input) {
			return;
		}

		input.setAttribute("role", "combobox");
		input.setAttribute("aria-autocomplete", "list");
		input.setAttribute("aria-controls", list.id);
		input.setAttribute("aria-expanded", "false");

		let timer = null;
		let controller = null;
		let lastQuery = null;
		let active = -1;

		function options() {
			return list.querySelectorAll("[role=option]");
		}

		function close() {
			list.hidden = true;
			input.setAttribute("aria-expanded", "false");
			setActive(-1);
		}

		function setActive(index) {
			const all = options();
			active = index;
			all.forEach(function(option, i) {
				option.setAttribute("aria-selected", i == index ? "true" : "false");
			});
			if(index >= 0) {
				input.setAttribute("aria-activedescendant", all[index].id);
				all[index].scrollIntoView({block: "nearest"});
			} else {
				input.removeAttribute("aria-activedescendant");
			}
		}

		function fill(names) {
			list.replaceChildren(...names.map(function(name, i) {
				const option = document.createElement("li");
				option.id = list.id + "-" + i;
				option.setAttribute("role", "option");
				option.textContent = name;
				return option;
			}));
			active = -1;
			if(names.length && document.activeElement == input) {
				list.hidden = false;
				input.setAttribute("aria-expanded", "true");
			} else {
				close();
			}
		}

		let chosen = false;
		function choose(option) {
			// pointerup and click can both arrive for one press
			if(chosen) {
				return;
			}
			chosen = true;
			input.value = option.textContent;
			lastQuery = input.value;
			close();
			input.form.requestSubmit();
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

		// a page restored from the back/forward cache can pick again
		window.addEventListener("pageshow", function() {
			chosen = false;
		});

		input.addEventListener("input", function() {
			clearTimeout(timer);
			timer = setTimeout(lookup, DELAY_MS);
		});

		input.addEventListener("keydown", function(e) {
			const count = options().length;
			if(e.key == "ArrowDown" || e.key == "ArrowUp") {
				if(!count) {
					return;
				}
				e.preventDefault();
				if(list.hidden) {
					list.hidden = false;
					input.setAttribute("aria-expanded", "true");
				}
				// -1 is the box itself, so stepping past either end returns to it
				let next = active + (e.key == "ArrowDown" ? 1 : -1);
				if(next >= count) {
					next = -1;
				} else if(next < -1) {
					next = count - 1;
				}
				setActive(next);
			} else if(e.key == "Enter" && !list.hidden && active >= 0) {
				e.preventDefault();
				choose(options()[active]);
			} else if(e.key == "Escape" && !list.hidden) {
				e.preventDefault();
				close();
			}
		});

		input.addEventListener("blur", close);

		// keep focus in the box while picking, so blur doesn't close the list
		// first. ios webkit then never sends the tap's click (a prevented
		// pointerdown cancels it), so a press and release on the same name
		// picks it. click stays for screen readers, which send only a click.
		let pressed = null;
		list.addEventListener("pointerdown", function(e) {
			e.preventDefault();
			pressed = e.target.closest("[role=option]");
		});
		list.addEventListener("pointerup", function(e) {
			const option = e.target.closest("[role=option]");
			if(option && option == pressed) {
				choose(option);
			}
			pressed = null;
		});
		list.addEventListener("pointercancel", function() {
			pressed = null;
		});
		list.addEventListener("click", function(e) {
			const option = e.target.closest("[role=option]");
			if(option) {
				choose(option);
			}
		});
	}

	if(document.readyState == "loading") {
		document.addEventListener("DOMContentLoaded", init);
	} else {
		init();
	}
})();
