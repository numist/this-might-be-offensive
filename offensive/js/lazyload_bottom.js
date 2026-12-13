/* infinite scroll for the lists that end in a "more…" link (p#morelink):
   the images list and thumbnails, discussions, audio, subscriptions, the
   hall of fame and the yearbook. when the link comes within a screen of the
   viewport, this fetches its page and appends that page's rows
   (li[data-fileid]) to the list that holds this page's rows, skipping any
   already shown (a new upload shifts the pages by one), then points the link
   at the page after. without javascript the link still pages normally.

   the viewer's thumbnail filters (hideFilteredThumbnails() in tmbolib.js)
   are each page's own business: a page that needs them on added rows
   watches its list with a MutationObserver. */
(function() {
	function init() {
		const more = document.querySelector('#morelink');
		if(!more || !('IntersectionObserver' in window)) return;
		const link = more.querySelector('a');
		if(!link) return;
		let loading = false;

		// the list this page's rows are in. #grid-container also holds the
		// list options menu, a ul of its own, so it can't just be "the ul".
		function list() {
			const rows = document.querySelectorAll('#grid-container li[data-fileid]');
			return rows.length ? rows[rows.length - 1].parentElement : null;
		}

		function done() {
			observer.disconnect();
			more.remove();
		}

		function load() {
			const target = list();
			if(loading || !target) return;
			loading = true;
			link.textContent = 'loading…';
			fetch(link.href, { credentials: 'same-origin' })
				.then(function(response) {
					if(!response.ok) throw new Error(response.status);
					return response.text();
				})
				.then(function(html) {
					const doc = new DOMParser().parseFromString(html, 'text/html');
					// not a list page (an error page, say): leave the link to retry by hand
					if(!doc.querySelector('#grid-container')) throw new Error('no list in the response');

					const rows = doc.querySelectorAll('#grid-container li[data-fileid]');
					if(!rows.length) {
						done();
						return;
					}
					rows.forEach(function(row) {
						const id = row.dataset.fileid;
						if(!target.querySelector(':scope > li[data-fileid="' + CSS.escape(id) + '"]')) {
							target.append(document.adoptNode(row));
						}
					});

					const next = doc.querySelector('#morelink a');
					if(!next) {
						done();
						return;
					}
					link.href = next.href;
					link.textContent = 'more…';
					loading = false;
					// still in view after a short page: keep going
					observer.unobserve(more);
					observer.observe(more);
				})
				.catch(function() {
					link.textContent = 'more…';
					loading = false;
					observer.disconnect();
				});
		}

		const observer = new IntersectionObserver(function(entries) {
			if(entries.some(function(entry) { return entry.isIntersecting; })) load();
		}, { rootMargin: '0px 0px 100% 0px' });
		observer.observe(more);
	}

	if(document.readyState === 'loading') {
		document.addEventListener('DOMContentLoaded', init);
	} else {
		init();
	}
})();
