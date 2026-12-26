/* comment boxes start a few lines tall and grow as you type, up to the
   max-block-size in theme.css, then scroll.

   this is javascript, not css field-sizing, because field-sizing makes the
   browser lay the whole page out again on every keystroke, and safari takes
   long enough over that on a long thread to make typing lag. here the box
   only changes size when the text outgrows it, so most keystrokes touch
   nothing but the box.

   it grows as you type. it only shrinks a moment after you stop deleting,
   and when the box gets focus (picui.js and the drafts discard button empty
   it without an input event), because measuring how small it can get means
   laying the page out again.

   without javascript the boxes keep their rows attribute's fixed size. */
(function() {
	const BOXES = ":is(#comment_form, #qc_form, .comment_editor, #newtopic_form) textarea";
	const SHRINK_DELAY = 400;
	const timers = new WeakMap();

	// make the box tall enough for its text, if it isn't. reading scrollHeight
	// of a box that already fits costs only the box's own layout.
	function grow(box) {
		if(box.scrollHeight <= box.clientHeight) {
			return;
		}
		const style = getComputedStyle(box);
		const height = box.scrollHeight
			+ parseFloat(style.borderTopWidth) + parseFloat(style.borderBottomWidth)
			+ "px";
		if(box.style.height != height) {
			box.style.height = height;
		}
	}

	// back to theme.css's starting size, then as tall as the text needs
	function fit(box) {
		box.dataset.autogrow = "";
		if(box.style.height) {
			box.style.height = "";
		}
		grow(box);
	}

	document.addEventListener("input", function(e) {
		const box = e.target;
		if(!(box instanceof HTMLTextAreaElement) || !box.matches(BOXES)) {
			return;
		}
		if(!("autogrow" in box.dataset)) {
			fit(box);
			return;
		}
		grow(box);
		if(box.style.height && e.inputType && e.inputType.startsWith("delete")) {
			clearTimeout(timers.get(box));
			timers.set(box, setTimeout(function() { fit(box); }, SHRINK_DELAY));
		}
	});

	document.addEventListener("focusin", function(e) {
		if(e.target instanceof HTMLTextAreaElement && e.target.matches(BOXES)) {
			fit(e.target);
		}
	});

	// after drafts.js, so a restored draft gets a box its size
	document.addEventListener("DOMContentLoaded", function() {
		document.querySelectorAll(BOXES).forEach(fit);
	});
})();
