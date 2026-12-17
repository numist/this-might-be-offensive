/* live updates for the images tab, its list (main.inc) and thumbnail
   (thumbs.inc) views, from the realtime socket.

   options:
     list       the ul of rows
     view       "list" or "thumb", which of an upload's html to add
     sort       the list's sort, "date_desc", "commented_desc" or "favorites_desc"
     firstPage  whether the list is its first page
     comments   the comments page link, without &fileid=

   a vote or comment bumps its row's counts. sorted newest first, a new image
   goes at the top of the first page. sorted by latest comment, a new image has
   no comments yet, so it's left out, and a comment with text moves its row to
   the top of the first page, with its "commented … ago" line and preview.
   sorted by favorites, a new image has none yet, so it's left out too. */
function imageListRealtime(socket, options) {
	const list = document.querySelector(options.list);
	if(!list) return;
	const commented = options.sort === 'commented_desc';

	function squelched(userid) {
		return typeof me !== 'undefined' && me.squelched.map(Number).includes(Number(userid));
	}

	// adds one to the number in row's selector, or in a new span of that
	// class at the end of the count link when the row doesn't show it yet
	function bump(row, selector) {
		let count = row.querySelector('.score ' + selector);
		if(!count) {
			count = document.createElement('span');
			count.className = selector.slice(1);
			count.textContent = '0';
			row.querySelector('.score a').append(count);
		}
		const n = parseInt(count.textContent, 10) + 1;
		count.textContent = n;
		return n;
	}

	// remarkPreview() in functions.inc: whitespace collapsed, cut to 240
	function preview(text) {
		const chars = Array.from(text.replace(/\s+/gu, ' ').trim());
		return chars.length > 240 ? chars.slice(0, 239).join('') + '…' : chars.join('');
	}

	// latestCommentLines() in functions.inc, for the list view
	function latestCommentLines(row, comment) {
		row.querySelectorAll('time ~ time, time ~ blockquote').forEach(function(old) {
			old.remove();
		});
		const hide = squelched(comment.userid);
		const link = document.createElement('a');
		link.href = options.comments + '&fileid=' + Number(comment.fileid)
		          + '&comment=' + Number(comment.id) + '#' + Number(comment.id);
		link.textContent = 'commented less than a minute ago';
		const time = document.createElement('time');
		time.dateTime = comment.timestamp;
		time.append(hide ? '' : comment.username + ' ', link);
		row.append(time);
		if(!hide) {
			const quote = document.createElement('blockquote');
			quote.textContent = preview(comment.comment);
			row.append(quote);
		}
	}

	socket.on('comment', function(comment) {
		const row = list.querySelector('li[data-fileid="' + Number(comment.fileid) + '"]');
		if(!row) return;

		if(comment.comment) {
			const n = bump(row, '.comments');
			row.querySelector('.score .commentlabel').textContent = n === 1 ? 'comment' : 'comments';
		}
		if(comment.vote === 'this is good') bump(row, '.goods');
		if(comment.vote === 'this is bad') bump(row, '.bads');
		if(comment.tmbo) bump(row, '.tmbos');

		if(!commented || !comment.comment) return;

		// the pic page steps through the list from the row's place in it
		row.querySelectorAll('a[href*="&ctx=commented&at="]').forEach(function(link) {
			link.href = link.href.replace(/&at=[^&#]*/, '&at=' + encodeURIComponent(comment.timestamp));
		});
		if(options.view === 'list') latestCommentLines(row, comment);
		if(options.firstPage) list.prepend(row);
	});

	socket.on('image', function(image) {
		if(!options.firstPage || options.sort !== 'date_desc' || squelched(image.userid)) return;
		list.insertAdjacentHTML('afterbegin', image.html[options.view]);
		if(options.view === 'thumb') hideFilteredThumbnails();
	});

	socket.emit('subscribe', '/uploads/*');
}
