<?php
	require_once("offensive/assets/imageSearch.inc");

	/* The comment, user and file search forms, shown on the search page and on
		the file search results page (content/findfile.inc). $find and $sort are
		the comment search's query and sort, and $example the search shown in
		its hint, picked at random from offensive/data/searchQuips.inc if null.
		The user and file boxes keep what was searched in them.
		offensive/js/finduser.js adds name suggestions to the user box, so a
		page that calls this should add it in head(). */
	function searchForms($find, $sort, $example = null) {
		if($example === null) {
			require("offensive/data/searchQuips.inc");
			$examples = array_values(array_filter($quips));
			$example = $examples[array_rand($examples)];
		}
?>
		<div class="entry">
				<form class="searchform" action="./">
					<input type="hidden" name="c" value="search"/>
					<input type="text" name="find" value="<?= htmlspecialchars($find) ?>" aria-describedby="find-hint"/>
					<select name="sort" aria-label="sort by">
						<option value="date_desc">newest first</option>
						<option value="relevance"<?= $sort == "relevance" ? " selected" : "" ?>>best match</option>
					</select>
					<input type="submit" value="search comments"/>
				</form>
				<div id="find-hint"><small>Use quotes to find exact phrases, e.g. "<?= htmlEscape($example) ?>"</small></div>
		</div>
		<div class="entry">
		<form class="searchform" action="finduser.php">
			<div>
				<input type="text" name="finduser" value="<?= array_key_exists("finduser", $_REQUEST) ? htmlspecialchars($_REQUEST['finduser']) : "" ?>" autocomplete="off"/>
				<ul id="finduser-names" role="listbox" aria-label="matching users" hidden></ul>
			</div>
			<input type="submit" value="find user"/>
		</form>

		</div>
		<div class="entry">
		<form class="searchform" action="./">
			<input type="text" name="findfile" value="<?= array_key_exists("findfile", $_REQUEST) ? htmlspecialchars($_REQUEST['findfile']) : "" ?>"<?= imageSearchEnabled() ? ' aria-describedby="findfile-hint"' : "" ?>/>
			<input type="hidden" name="c" value="findfile"/>
<?php if(imageSearchEnabled()) {
			// the hidden titles=0 is sent when the switch is off; the
			// switch's own titles=1, after it, wins when it's on.
?>
			<input type="hidden" name="titles" value="0"/>
			<label><input type="checkbox" switch name="titles" value="1"<?= imageSearchTitlesOnly() ? " checked" : "" ?>/> titles only (faster)</label>
<?php } ?>
			<input type="submit" value="find file or topic"/>
		</form>
<?php if(imageSearchEnabled()) { ?>
		<div id="findfile-hint"><small>Turn off titles only to also find pictures that look like what you type, e.g. "a dog on a beach".</small></div>
<?php } ?>
		</div>
<?php
	}

	/* searchForms() in the box under the tabs. Above results ($results) the
		box is a <details>, so the forms can be folded away to leave the
		results the room: open on wide screens, and closed on phones by the
		script after it, before the page is first drawn. Without JavaScript
		it stays open. */
	function searchFormsBox($find, $sort, $example, $results) {
		if(!$results) {
			?><div class="bluebox"><?php
			searchForms($find, $sort, $example);
			?></div><?php
			return;
		}
?>
	<details class="bluebox" open>
		<summary>search again</summary>
<?php
		searchForms($find, $sort, $example);
?>
	</details>
	<script>
		if(matchMedia("(width < 800px)").matches) {
			document.currentScript.previousElementSibling.open = false;
		}
	</script>
<?php
	}
?>