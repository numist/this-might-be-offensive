/* unsent comments survive leaving the page. a comment box with
   data-draft="<userid>:<fileid>" saves what's typed in it to localStorage, and
   an empty box gets it back on the next visit with a note to discard it. the
   comments page form and the quick comment box on the pic page share a key, so
   a draft started in one shows up in the other.

   with the realtime socket up, the comments page form and the quick comment
   box post with ajax, and comments.inc and picui.js fire tmbo:commentposted
   when that worked. without it the comments page form posts and navigates
   away, so the draft is marked submitted and cleared when the page after the
   post lands on the new comment (its #id, by this user). a failed post leaves
   it in place.

   drafts expire after a week, only the newest MAX_DRAFTS are kept, and logging
   out clears them all. without javascript none of this runs and the forms
   behave as they always have. */
(function() {
	const PREFIX = "tmbo:draft:";
	const MAX_AGE = 7 * 24 * 60 * 60 * 1000;
	const MAX_DRAFTS = 20;
	// how long after a submit the next page may count as its success
	const SUBMIT_WINDOW = 5 * 60 * 1000;
	const SAVE_DELAY = 500;

	function read(key) {
		try {
			const draft = JSON.parse(localStorage.getItem(key));
			return draft && typeof draft.text == "string" ? draft : null;
		} catch(e) {
			return null;
		}
	}

	function write(key, draft) {
		try {
			localStorage.setItem(key, JSON.stringify(draft));
		} catch(e) {
			// full or disabled storage: drafts are a nicety, not worth an error
		}
	}

	function remove(key) {
		try {
			localStorage.removeItem(key);
		} catch(e) {}
	}

	function draftKeys() {
		const keys = [];
		try {
			for(let i = 0; i < localStorage.length; i++) {
				const key = localStorage.key(i);
				if(key.startsWith(PREFIX)) keys.push(key);
			}
		} catch(e) {}
		return keys;
	}

	// drop expired and unreadable drafts, then all but the newest MAX_DRAFTS
	function prune() {
		const now = Date.now();
		const kept = [];
		draftKeys().forEach(function(key) {
			const draft = read(key);
			if(!draft || !(now - draft.saved < MAX_AGE)) {
				remove(key);
			} else {
				kept.push({ key: key, saved: draft.saved });
			}
		});
		kept.sort(function(a, b) { return b.saved - a.saved; });
		kept.slice(MAX_DRAFTS).forEach(function(entry) { remove(entry.key); });
	}

	// the page after a comments page post: the post worked if the url points
	// at a comment by this user and the submit was recent
	function postSucceeded(draft, userid) {
		if(!draft.submitted || Date.now() - draft.submitted > SUBMIT_WINDOW) return false;
		const id = decodeURIComponent(location.hash.slice(1));
		const entry = id && document.getElementById(id);
		return !!entry && entry.matches(".entry.u" + userid);
	}

	function restoredNote(textarea, key) {
		const note = document.createElement("div");
		note.setAttribute("role", "status");
		const small = document.createElement("small");
		const discard = document.createElement("button");
		discard.type = "button";
		discard.className = "linkbutton";
		discard.textContent = "discard";
		discard.addEventListener("click", function() {
			textarea.value = "";
			remove(key);
			note.remove();
			textarea.focus();
		});
		small.append("restored draft · ", discard);
		note.append(small);
		return note;
	}

	function setUp(textarea) {
		const [userid, fileid] = textarea.dataset.draft.split(":");
		const key = PREFIX + userid + ":" + fileid;
		let timer = null;
		let note = null;

		function save() {
			clearTimeout(timer);
			timer = null;
			if(textarea.value.trim() == "") {
				remove(key);
			} else {
				write(key, { text: textarea.value, saved: Date.now() });
			}
		}

		function clear() {
			clearTimeout(timer);
			timer = null;
			remove(key);
			if(note) {
				note.remove();
				note = null;
			}
		}

		const draft = read(key);
		if(draft && postSucceeded(draft, userid)) {
			remove(key);
		} else if(draft && textarea.value == "") {
			// the browser may already have put something back (back/forward,
			// form restore); that wins, and there's nothing to announce
			textarea.value = draft.text;
			// a post that didn't land; it's an ordinary draft again
			if(draft.submitted) write(key, { text: draft.text, saved: draft.saved });
			note = restoredNote(textarea, key);
			textarea.before(note);
		}

		textarea.addEventListener("input", function() {
			clearTimeout(timer);
			timer = setTimeout(save, SAVE_DELAY);
		});

		// leaving or backgrounding the page before the debounce fires
		window.addEventListener("pagehide", function() {
			if(timer) save();
		});
		document.addEventListener("visibilitychange", function() {
			if(document.visibilityState == "hidden" && timer) save();
		});

		const form = textarea.form;
		if(form && form.method.toLowerCase() == "post") {
			form.addEventListener("submit", function() {
				save();
				const current = read(key);
				if(current) {
					current.submitted = Date.now();
					write(key, current);
				}
			});
		}

		document.addEventListener("tmbo:commentposted", function(e) {
			if(String(e.detail.fileid) == fileid) clear();
		});
	}

	document.addEventListener("DOMContentLoaded", function() {
		prune();
		document.querySelectorAll("textarea[data-draft]").forEach(setUp);
	});

	// drafts belong to whoever is logged in; don't leave them for the next
	// person on a shared computer
	document.addEventListener("submit", function(e) {
		if(e.target.matches("form[action$='logout.php']")) {
			draftKeys().forEach(remove);
		}
	});
})();
