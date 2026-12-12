/*
 * editing your own comments on the comments page, and showing the earlier
 * versions of edited ones (content/comments.inc). the server has the rules
 * (offensive/assets/commentEdit.inc); this only makes them pleasant:
 *
 * - an entry that can still be edited carries data-edit-seconds, the time
 *   left to start an edit when it was rendered. on your own entries the
 *   edit button counts that down, from the server's number rather than this
 *   computer's clock, and goes away at 0.
 * - the button is a form that works without javascript (comment_parts.inc,
 *   content/editcomment.inc). here it opens an editor in place instead.
 *   opening it starts an edit session on the server, and a save is accepted
 *   until the session ends, even after the countdown reached 0.
 * - the editor changes the text, the vote, or both. a comment with no text
 *   only gets the vote.
 * - the "edited" link opens the comment's earlier versions under it.
 *
 * comments.inc passes edits that come in over the realtime socket to
 * commentEdit.update().
 */
const commentEdit = (function() {
	'use strict';

	// entries whose edit button is counting down
	const counting = new Set();
	let timer = null;

	// m:ss
	function clock(seconds) {
		seconds = Math.max(0, Math.ceil(seconds));
		const s = seconds % 60;
		return Math.floor(seconds / 60) + ':' + (s < 10 ? '0' : '') + s;
	}

	function mine(entry) {
		return typeof me != 'undefined' && me.id && entry.classList.contains('u' + me.id);
	}

	function squelched(userid) {
		return typeof me != 'undefined' && me.squelched.map(Number).indexOf(Number(userid)) != -1;
	}

	// a POST to the api. rejects with an Error carrying the http status and
	// the server's message.
	function post(method, params) {
		return fetch('/offensive/api.php/' + method + '.json', {
			method: 'POST',
			body: new URLSearchParams(params)
		}).then(function(response) {
			return response.json().catch(function() {
				return null;
			}).then(function(data) {
				if(response.ok)
					return data;
				const error = new Error(typeof data == 'string' ? data.replace(/^ERROR: /, '') : method + ': ' + response.status);
				error.status = response.status;
				throw error;
			});
		});
	}

	// html from the server as nodes
	function parse(html) {
		const template = document.createElement('template');
		template.innerHTML = html;
		return template.content;
	}

	/* the edit button and its countdown */

	function editForm(entry) {
		return entry.querySelector(':scope > .comment_meta > form.comment_edit');
	}

	// pages rendered for the viewer have the form already. comments that
	// arrive later get one like it.
	function makeEditForm(entry) {
		const form = document.createElement('form');
		form.className = 'comment_edit';
		form.method = 'post';
		form.action = '/offensive/?c=editcomment';
		const id = document.createElement('input');
		id.type = 'hidden';
		id.name = 'id';
		id.value = entry.id;
		const button = document.createElement('button');
		button.type = 'submit';
		button.className = 'linkbutton';
		form.append(id, button);
		const meta = entry.querySelector(':scope > .comment_meta');
		meta.insertBefore(form, meta.querySelector(':scope > a.edited') || meta.lastElementChild);
		return form;
	}

	// shows or hides the edit button of an entry as data-edit-seconds says.
	// the countdown starts the first time; after that it carries on, so
	// opening and cancelling the editor doesn't restart it.
	function setUp(entry) {
		const seconds = Number(entry.dataset.editSeconds);
		let form = editForm(entry);
		if(!mine(entry) || !(seconds > 0) || !entry.querySelector(':scope > .comment_meta')) {
			if(form)
				form.remove();
			counting.delete(entry);
			return;
		}
		if(!form)
			form = makeEditForm(entry);
		const button = form.querySelector('button');
		button.textContent = 'edit (';
		const time = document.createElement('span');
		time.setAttribute('aria-hidden', 'true');
		button.append(time, ')');
		if(entry.editDeadline === undefined)
			entry.editDeadline = performance.now() + seconds * 1000;
		delete entry.editMinutes;
		counting.add(entry);
		tick();
		if(!timer)
			timer = setInterval(tick, 1000);
	}

	// performance.now() rather than counting ticks, which browsers slow down
	// in background tabs
	function tick() {
		const now = performance.now();
		counting.forEach(function(entry) {
			const form = editForm(entry);
			const left = (entry.editDeadline - now) / 1000;
			if(!entry.isConnected || !form || left <= 0) {
				if(form)
					form.remove();
				counting.delete(entry);
				return;
			}
			const button = form.querySelector('button');
			button.querySelector('span').textContent = clock(left);
			// a screen reader hears the minutes, not every second
			const minutes = Math.ceil(left / 60);
			if(entry.editMinutes !== minutes) {
				entry.editMinutes = minutes;
				button.setAttribute('aria-label', 'edit, ' + (minutes == 1 ? 'under a minute' : 'about ' + minutes + ' minutes') + ' left');
			}
		});
		if(counting.size == 0 && timer) {
			clearInterval(timer);
			timer = null;
		}
	}

	/* the editor */

	function editor(entry) {
		return entry.querySelector(':scope > form.comment_editor');
	}

	// the text goes into the new comment box below the thread, for an edit
	// that can't be saved any more
	function moveToCommentForm(text) {
		const box = document.querySelector('#comment_form textarea[name=comment]');
		if(!box)
			return false;
		box.value = box.value ? box.value + '\n\n' + text : text;
		box.dispatchEvent(new Event('input', { bubbles: true }));
		box.focus();
		return true;
	}

	function open(entry, data) {
		const body = entry.querySelector(':scope > .comment_body');
		const meta = entry.querySelector(':scope > .comment_meta');
		const form = document.createElement('form');
		form.className = 'comment_editor';
		form.dataset.revision = data.revision;
		// a comment with no text only gets the vote (content/editcomment.inc)
		// no data-draft: an edit draft would be stale long before it came back
		let textarea = null;
		if(data.comment !== '') {
			textarea = document.createElement('textarea');
			textarea.name = 'comment';
			textarea.rows = 6;
			textarea.setAttribute('aria-label', 'edit your comment');
			textarea.value = data.comment;
			form.append(textarea);
		}
		// switching is always fine. taking it back only from a comment with
		// text, or nothing would be left.
		if(data.vote) {
			const votes = document.createElement('p');
			votes.setAttribute('role', 'radiogroup');
			votes.setAttribute('aria-label', 'your vote');
			const choices = [['this is good', '[ this is good ]'], ['this is bad', '[ this is bad ]']];
			if(textarea)
				choices.push(['novote', 'no vote']);
			choices.forEach(function(choice) {
				const label = document.createElement('label');
				const radio = document.createElement('input');
				radio.type = 'radio';
				radio.name = 'vote';
				radio.value = choice[0];
				radio.checked = choice[0] == data.vote;
				label.append(radio, ' ' + choice[1]);
				votes.append(label, ' ');
			});
			form.append(votes);
		}
		const note = document.createElement('p');
		note.className = 'note';
		note.setAttribute('role', 'status');
		const buttons = document.createElement('p');
		const save = document.createElement('input');
		save.type = 'submit';
		save.value = 'save';
		const cancel = document.createElement('button');
		cancel.type = 'button';
		cancel.className = 'linkbutton';
		cancel.textContent = 'cancel';
		// how long a save will still go through, muted like the times in the
		// author line. a screen reader hears it on request, not every second.
		const left = document.createElement('span');
		left.className = 'timestamp';
		left.setAttribute('role', 'timer');
		buttons.append(left, cancel, save);
		form.append(note, buttons);
		body.hidden = true;
		entry.insertBefore(form, meta);
		const editButton = editForm(entry);
		if(editButton)
			editButton.hidden = true;

		if(textarea) {
			textarea.focus();
			textarea.setSelectionRange(textarea.value.length, textarea.value.length);
		} else {
			form.querySelector('input[name=vote]:checked').focus();
		}

		// the time left to save, beside the buttons
		let deadline = performance.now() + data.seconds * 1000;
		let expired = false;
		function count() {
			const seconds = (deadline - performance.now()) / 1000;
			left.textContent = clock(seconds) + ' left to save';
			// the last minute stands out (styles/theme.css)
			left.toggleAttribute('data-ending', seconds <= 60);
			return seconds;
		}
		count();
		const sessionTimer = setInterval(function() {
			if(!form.isConnected) {
				clearInterval(sessionTimer);
				return;
			}
			if(count() <= 0) {
				clearInterval(sessionTimer);
				left.textContent = '';
				tooLate();
			}
		}, 1000);

		function close() {
			clearInterval(sessionTimer);
			form.remove();
			body.hidden = false;
			if(editButton)
				editButton.hidden = false;
			setUp(entry);
		}

		// the text stays, with a way to post it as a new comment instead
		function tooLate(message) {
			expired = true;
			note.textContent = (message || "it's too late to save this as an edit") + '. ';
			const move = document.createElement('button');
			move.type = 'button';
			move.className = 'linkbutton';
			move.textContent = 'post it as a new comment instead';
			move.addEventListener('click', function() {
				if(moveToCommentForm(textarea.value))
					close();
			});
			// a vote alone has no text to move
			if(textarea)
				note.append(move);
			save.disabled = true;
		}

		cancel.addEventListener('click', close);

		form.addEventListener('keydown', function(e) {
			if(e.key == 'Escape') {
				e.preventDefault();
				close();
			} else if(e.key == 'Enter' && (e.ctrlKey || e.metaKey)) {
				e.preventDefault();
				form.requestSubmit();
			}
		});

		form.addEventListener('submit', function(e) {
			e.preventDefault();
			if(expired || save.disabled)
				return;
			save.disabled = true;
			note.textContent = 'saving…';
			const params = { id: entry.id, revision: form.dataset.revision, html: 1 };
			if(textarea)
				params.comment = textarea.value;
			const vote = form.querySelector('input[name=vote]:checked');
			if(vote)
				params.vote = vote.value;
			post('editcomment', params).then(function(comment) {
				// not tmbo:commentposted: that's for the new comment box's draft
				clearInterval(sessionTimer);
				form.remove();
				body.hidden = false;
				if(editButton)
					editButton.hidden = false;
				update(comment);
			}).catch(function(error) {
				console.error(error);
				save.disabled = false;
				if(error.status == 403) {
					tooLate(error.message);
				} else if(error.status == 409) {
					// someone saved it from another tab. show what's there now
					// and keep this text, so saving again replaces it.
					note.textContent = 'this comment was changed somewhere else. what it says now is above; save again to replace it with your text.';
					body.hidden = false;
					post('begineditcomment', { id: entry.id }).then(function(data) {
						form.dataset.revision = data.revision;
						deadline = performance.now() + data.seconds * 1000;
						return fetch('/offensive/api.php/getcomments.json?' + new URLSearchParams({ id: entry.id, html: 1 }));
					}).then(function(response) {
						return response.json();
					}).then(function(comments) {
						if(comments.length)
							update(comments[0]);
					}).catch(function(error) {
						console.error(error);
						tooLate(error.message);
					});
				} else if(error.status == 400) {
					note.textContent = error.message + '.';
				} else {
					note.textContent = "that didn't save. try again?";
				}
			});
		});
	}

	function begin(entry, form) {
		const button = form.querySelector('button');
		if(button.disabled || editor(entry))
			return;
		button.disabled = true;
		post('begineditcomment', { id: entry.id }).then(function(data) {
			open(entry, data);
		}).catch(function(error) {
			console.error(error);
			if(error.status == 403 || error.status == 404) {
				form.remove();
				counting.delete(entry);
			}
		}).finally(function() {
			button.disabled = false;
		});
	}

	/* earlier versions */

	function toggleHistory(entry, link) {
		let list = entry.querySelector(':scope > ol.comment_history');
		if(list) {
			list.hidden = !list.hidden;
			// the row above it goes with it
			list.previousElementSibling.hidden = list.hidden;
			link.setAttribute('aria-expanded', String(!list.hidden));
			return;
		}
		if(link.dataset.loading)
			return;
		link.dataset.loading = '1';
		fetch('/offensive/api.php/getcommentrevisions.json?' + new URLSearchParams({ id: entry.id })).then(function(response) {
			if(!response.ok)
				throw new Error('getcommentrevisions: ' + response.status);
			return response.json();
		}).then(function(versions) {
			list = document.createElement('ol');
			list.className = 'comment_history';
			list.setAttribute('aria-label', 'earlier versions of this comment');
			versions.forEach(function(version, i) {
				const item = document.createElement('li');
				const time = document.createElement('div');
				time.className = 'timestamp';
				time.textContent = version.timestamp + (i == versions.length - 1 ? ' (current)' : '');
				item.append(time);
				// the first as posted. each later one as what it changed, or
				// as its text with the toggle off (styles/theme.css)
				if(version.diff) {
					const changes = document.createElement('div');
					changes.dataset.version = 'changes';
					changes.append(parse(version.diff));
					item.append(changes);
				}
				const text = document.createElement('div');
				if(version.diff)
					text.dataset.version = 'text';
				text.append(parse(version.html));
				item.append(text);
				list.append(item);
			});
			// the same row as the history page (content/commenthistory.inc):
			// the "show diff" toggle, and a close button across from it
			const meta = entry.querySelector(':scope > .comment_meta');
			const row = document.createElement('p');
			if(versions.length > 1) {
				const label = document.createElement('label');
				const box = document.createElement('input');
				box.type = 'checkbox';
				box.name = 'show_diff';
				box.setAttribute('switch', '');
				box.checked = true;
				label.append(box, 'show diff');
				row.append(label);
			}
			const close = document.createElement('button');
			close.type = 'button';
			close.className = 'linkbutton';
			close.setAttribute('aria-label', 'close the history');
			close.textContent = '×';
			close.addEventListener('click', function() {
				toggleHistory(entry, link);
				link.focus();
			});
			row.append(close);
			entry.insertBefore(row, meta);
			entry.insertBefore(list, meta);
			link.setAttribute('aria-expanded', 'true');
		}).catch(function(error) {
			// the link still goes to the history page
			console.error(error);
			location.href = link.href;
		}).finally(function() {
			delete link.dataset.loading;
		});
	}

	/* changes */

	// a comment from the api or the socket, after an edit: its text, its
	// "edited" link and its edit button change in place. the rest of the
	// author line stays, since its vote tallies count from the top of the
	// page. an editor that's open stays open; its save will say the comment
	// changed.
	function update(comment) {
		const entry = document.getElementById(String(comment.id));
		if(!entry || !entry.matches('.entry') || !comment.html)
			return;
		const fresh = parse(comment.html).querySelector('.entry');
		if(!fresh)
			return;

		const body = entry.querySelector(':scope > .comment_body');
		if(body) {
			if(squelched(comment.userid))
				body.innerHTML = '<div class="squelched">[ squelched ]</div>';
			else
				body.replaceChildren(...fresh.querySelector('.comment_body').childNodes);
		}

		const meta = entry.querySelector(':scope > .comment_meta');
		const edited = fresh.querySelector('.comment_meta > a.edited');
		const old = meta && meta.querySelector(':scope > a.edited');
		if(old)
			old.remove();
		if(meta && edited)
			meta.insertBefore(edited, meta.lastElementChild);

		// a changed vote. its tooltip had the running totals up to it, which
		// are off by one now, so the new one has none. an edit can't add a
		// vote, only switch or drop one.
		['tig', 'tib'].forEach(function(name) {
			entry.classList.toggle(name, fresh.classList.contains(name));
		});
		const vote = meta && meta.querySelector('.comment_votes > .vote:is(.good, .bad)');
		if(vote) {
			const now = fresh.querySelector('.comment_meta .comment_votes > .vote:is(.good, .bad)');
			if(!now) {
				const votes = vote.parentElement;
				vote.remove();
				if(!votes.querySelector('.vote'))
					votes.remove();
			} else if(now.className != vote.className) {
				now.removeAttribute('title');
				vote.replaceWith(now);
			}
		}

		// the old history is out of date, and the row above it goes too
		const history = entry.querySelector(':scope > ol.comment_history');
		if(history) {
			if(history.previousElementSibling && history.previousElementSibling.matches('p'))
				history.previousElementSibling.remove();
			history.remove();
		}

		// a save starts a new window, and its countdown starts over
		if(fresh.dataset.editSeconds)
			entry.dataset.editSeconds = fresh.dataset.editSeconds;
		else
			delete entry.dataset.editSeconds;
		delete entry.editDeadline;
		if(!editor(entry))
			setUp(entry);
	}

	function init() {
		const list = document.getElementById('commentList');
		if(!list)
			return;

		list.querySelectorAll(':scope > .entry[data-edit-seconds]').forEach(setUp);

		// comments.inc adds comments as they come in
		new MutationObserver(function(records) {
			records.forEach(function(record) {
				record.addedNodes.forEach(function(node) {
					if(node.nodeType == 1 && node.matches('.entry[data-edit-seconds]'))
						setUp(node);
				});
			});
		}).observe(list, { childList: true });

		list.addEventListener('submit', function(e) {
			const form = e.target;
			if(!form.matches('form.comment_edit'))
				return;
			e.preventDefault();
			begin(form.closest('.entry'), form);
		});

		list.addEventListener('click', function(e) {
			const link = e.target.closest('a.edited[data-history]');
			if(!link || e.ctrlKey || e.metaKey || e.shiftKey || e.button != 0)
				return;
			e.preventDefault();
			toggleHistory(link.closest('.entry'), link);
		});
	}

	if(document.readyState == 'loading')
		document.addEventListener('DOMContentLoaded', init);
	else
		init();

	return { update: update };
})();
