String.prototype.htmlescape = function () {
	return(
		this.replace(/&/g,'&amp;').
		     replace(/>/g,'&gt;').
		     replace(/</g,'&lt;').
		     replace(/"/g,'&quot;')
	);
};

if (typeof String.prototype.startsWith != 'function') {
  String.prototype.startsWith = function (str){
    return this.indexOf(str) == 0;
  };
}

if (typeof String.prototype.endsWith != 'function') {
  String.prototype.endsWith = function (str) {
    if(this.length < str.length) {
      // if this.length - str.length == -1, this could cause a false positive
      return false;
    }

    return this.lastIndexOf(str) == this.length - str.length;
  }
}

if (typeof String.prototype.parseInt != 'function') {
  String.prototype.parseInt = function () {
    return parseInt(this);
  }
}

// swap the thumbnails of uploads the viewer filters out (nsfw, tmbo, bad)
// for a placeholder, showing the real one while the pointer is over it.
function hideFilteredThumbnails() {
	var filtered = '/offensive/graphics/th-filtered.gif';
	var selectors = ['nsfw', 'tmbo', 'bad'].filter(function(filter) {
		return me['hide_' + filter];
	}).map(function(filter) {
		return '.thumbcontainer img.' + filter;
	});
	if(!selectors.length) {
		return;
	}
	document.querySelectorAll(selectors.join(',')).forEach(function(img) {
		if(img.dataset.originalSrc !== undefined) {
			return;
		}
		img.dataset.originalSrc = img.getAttribute('src');
		img.setAttribute('src', filtered);
		img.addEventListener('mouseenter', function() {
			img.setAttribute('src', img.dataset.originalSrc);
		});
		img.addEventListener('mouseleave', function() {
			img.setAttribute('src', filtered);
		});
	});
}

(function($) {
	$.fn.hasAttr = function(name) {  
	  // fucking browsers.
	  return this.attr(name) !== undefined && this.attr(name) !== false;
	};
  $.fn.setCaretPosition = function(pos) {
		if(this.length == 0) return this;
		var self = this.get(0);
    if (self.setSelectionRange) {
      self.setSelectionRange(pos, pos);
    } else if (self.createTextRange) {
      var range = self.createTextRange();
      range.collapse(true);
      range.moveEnd('character', pos);
      range.moveStart('character', pos);
      range.select();
    }
		return this;
  };
	$.fn.hideFilteredThumbnails = function() {
		hideFilteredThumbnails();
	};
	$.fn.getCaretPosition = function() {
		if(this.length == 0) return undefined;
		if(this.filter(":focus").length == 0) return undefined;
		var self = this.get(0);

	  if (self.selectionStart) { 
	    return self.selectionStart; 
	  } else if (document.selection) { 
	    self.focus(); 

	    var r = document.selection.createRange(); 
	    if (r == null) { 
	      return 0; 
	    } 

	    var re = self.createTextRange(), 
	        rc = re.duplicate(); 
	    re.moveToBookmark(r.getBookmark()); 
	    rc.setEndPoint('EndToStart', re); 

	    return rc.text.length; 
	  }  
	  return 0;
	}
})(jQuery);

function getURLParam(param) {
  var href = window.location.href;
  if(href.indexOf("?") > -1) {
    var query = href.substr(href.indexOf("?") + 1).toLowerCase().split("&");
    for(var i = 0; i < query.length; i++ ){
      if(query[i].startsWith(param.toLowerCase() + "=")) {
        return unescape(query[i].split("=")[1]);
      } else if(query[i] == param.toLowerCase()) {
        return true;
      }
    }
  }
  return false;
}

var _TMBOsocket;

function getSocket(token, callback) {
	$(function() {
		if (_TMBOsocket) {
			callback(_TMBOsocket);
			return;
		}
		var host = location.host;
		// Randomize the host name if we can
		if (!(/(\d{1,3}\.){3}\d{1,3}/.test(host))) {
			host = 'realtime' + Math.floor(Math.random() * 1000000) + '.' + host
		}
		_TMBOsocket = io.connect(host + '?token=' + token);
		callback(_TMBOsocket);
	});
}

/* image rollover stuff */
function changesrc(a,im)
{
	x = eval("document."+a);
	x.src=im;
}

/* "show link previews": shows every link preview inline (theme.css). kept per
   device, so a phone and a desktop can differ. this runs in <head> so the page
   doesn't render with previews hidden and then jump. */
(function() {
	var key = "link_previews";
	var root = document.documentElement;
	var selector = "input[name=link_previews]";

	try {
		if(localStorage.getItem(key) == "inline") {
			root.dataset.linkPreviews = "inline";
		}
	} catch(e) {}

	document.addEventListener("DOMContentLoaded", function() {
		document.querySelectorAll(selector).forEach(function(input) {
			input.checked = root.dataset.linkPreviews == "inline";
		});
	});

	// "hide" in an inline preview is a label for the toggle, which works
	// without javascript, but clicking it focuses the checkbox at the top of
	// the thread and the browser scrolls up to it.  with javascript, flip the
	// box here instead, and since every preview above collapses too, keep the
	// comment where it was on screen.
	var anchor = null;
	document.addEventListener("click", function(e) {
		var label = e.target.closest("[popover] label");
		var input = label && document.getElementById(label.htmlFor);
		if(!input) return;
		e.preventDefault();
		var entry = label.closest(".entry") || label;
		anchor = { entry: entry, top: entry.getBoundingClientRect().top };
		input.checked = !input.checked;
		input.dispatchEvent(new Event("change", { bubbles: true }));
	});

	document.addEventListener("change", function(e) {
		if(!e.target.matches(selector)) return;
		if(e.target.checked) {
			root.dataset.linkPreviews = "inline";
		} else {
			delete root.dataset.linkPreviews;
		}
		try {
			if(e.target.checked) {
				localStorage.setItem(key, "inline");
			} else {
				localStorage.removeItem(key);
			}
		} catch(e) {}
		if(anchor) {
			window.scrollBy(0, anchor.entry.getBoundingClientRect().top - anchor.top);
			anchor = null;
		}
	});
})();

/* "collapse votes" on the comments page (theme.css) works without javascript
   but only for the page it's on. with javascript, the choice is saved as the
   collapse_votes pref, so every thread opens the same way. */
document.addEventListener("change", function(e) {
	if(!e.target.matches("input[name=collapse_votes]")) return;
	fetch("/offensive/api.php/set_preference.json", {
		method: "POST",
		body: new URLSearchParams({
			key: "collapse_votes",
			value: e.target.checked ? "1" : "0"
		})
	});
});

/* a vote in the list a collapsed row opens links to that comment, which
   shows it. close the list so it doesn't cover it. */
document.addEventListener("click", function(e) {
	var link = e.target.closest("#commentList [popover] a[href^='#']");
	if(link) link.closest("[popover]").hidePopover();
});

/* a form with data-autosave saves itself in the background whenever one of
   its controls changes (prefSwitch() in functions.inc, the settings page),
   and theme.css hides its save button. the server answers with a redirect,
   which isn't followed: it would only fetch the page again. if the save
   fails, the form submits the usual way, which reloads the page with
   whatever the server says. without javascript the save button does it. */
document.addEventListener("change", async (e) => {
	const form = e.target.form;
	if(!form || !form.matches("[data-autosave]")) return;
	if(!form.checkValidity()) {
		form.reportValidity();
		return;
	}
	const post = form.method == "post";
	const data = new FormData(form);
	const url = new URL(form.action);
	if(!post) url.search = new URLSearchParams(data);
	try {
		const res = await fetch(url, {method: form.method, body: post ? data : null, redirect: "manual"});
		if(res.ok || res.type == "opaqueredirect") return;
	} catch(err) {}
	form.requestSubmit();
});
