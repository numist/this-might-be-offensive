// the favorite toggles that favoriteToggle() (offensive/assets/functions.inc)
// puts on the pic and comments pages. without JavaScript each is a form that
// posts to favorite.php and comes back to the page. this posts it in place
// instead, and updates every toggle for the same upload (the comments page
// has two).
document.addEventListener("submit", async (e) => {
	const form = e.target;
	if(!(form instanceof HTMLFormElement) || !form.matches("form.favorite")) return;
	e.preventDefault();

	const button = form.querySelector("button");
	// a second press while the first is on its way would send the same state
	if(button.disabled) return;
	button.disabled = true;

	try {
		const response = await fetch(form.action, {
			method: "POST",
			body: new FormData(form),
			headers: { "Accept": "application/json" },
			credentials: "same-origin"
		});
		if(!response.ok) throw new Error(response.status);
		const data = await response.json();
		for(const other of document.querySelectorAll("form.favorite")) {
			if(other.elements.fileid.value != data.fileid) continue;
			other.elements.on.value = data.favorited ? "0" : "1";
			const b = other.querySelector("button");
			b.toggleAttribute("data-favorited", data.favorited);
			b.querySelector("span").textContent = data.favorited ? "unfavorite" : "favorite";
			b.title = data.favorited ? "take this off your favorites" : "add this to your favorites";
		}
	} catch(err) {
		// fall back to the plain form post, which reloads the page
		form.submit();
	} finally {
		button.disabled = false;
	}
});
