<?php
	require_once("offensive/assets/imageSearch.inc");

	/* The comment, image (when imageSearchEnabled()), user and file search
		forms, shown on the search page and on the file and image search results
		pages (content/findfile.inc, content/findimage.inc). $find and $sort are
		the comment search's query and sort, and $example the search shown in
		its hint, picked at random from offensive/data/searchQuips.inc if null.
		The image, user and file boxes keep what was searched in them.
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
<?php if(imageSearchEnabled()) { ?>
		<div class="entry">
		<form class="searchform" action="./">
			<input type="hidden" name="c" value="findimage"/>
			<input type="text" name="findimage" value="<?= array_key_exists("findimage", $_REQUEST) ? htmlspecialchars($_REQUEST['findimage']) : "" ?>" aria-describedby="findimage-hint"/>
			<input type="submit" value="find pictures"/>
		</form>
		<div id="findimage-hint"><small>Describe what's in the picture, e.g. "a dog on a beach". Slow: allow a second or two.</small></div>
		</div>
<?php } ?>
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
			<input type="text" name="findfile" value="<?= array_key_exists("findfile", $_REQUEST) ? htmlspecialchars($_REQUEST['findfile']) : "" ?>"/>
			<input type="hidden" name="c" value="findfile"/>
			<input type="submit" value="find file or topic"/>
		</form>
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