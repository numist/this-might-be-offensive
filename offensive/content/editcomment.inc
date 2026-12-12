<?php
	/*
	 * editing your own comment without javascript. the edit button
	 * (commentEditForm() in templates/comment_parts.inc) posts here with an
	 * id: that opens the editor, which starts an edit session
	 * (core_begineditcomment()). the editor posts back with the text, which is
	 * saved (core_editcomment()) and then shown in its thread, the same
	 * post-redirect-get as posting a comment. a save that's refused shows the
	 * text again, with a way to post it as a new comment instead.
	 * offensive/js/commentedit.js does all of this in place instead.
	 */
	require_once("admin/mysqlConnectionInfo.inc");
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/functions.inc");
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/tabs.inc");

	function title() {
		return "edit your comment";
	}

	function start() {
		global $editComment, $editData, $editText, $editError;
		mustLogIn();

		$id = isset($_POST["id"]) ? $_POST["id"] : null;
		if($_SERVER["REQUEST_METHOD"] != "POST" || !is_intger($id)) {
			header("Location: ".Link::mainpage());
			exit;
		}

		$editComment = new Comment((int)$id);
		if(!$editComment->exists()) {
			require("offensive/404.php");
		}

		if(!csrfValid()) {
			$editError = "that edit button was too old to use. go back, reload the page and try again";
			$editText = isset($_POST["comment"]) && is_string($_POST["comment"]) ? $_POST["comment"] : null;
			return;
		}

		try {
			// the editor posts the text, the vote, or both
			if(array_key_exists("comment", $_POST) || array_key_exists("vote", $_POST)) {
				$args = array(
					"id" => (int)$id,
					"revision" => isset($_POST["revision"]) && is_intger($_POST["revision"]) ? $_POST["revision"] : ""
				);
				if(array_key_exists("comment", $_POST)) {
					$editText = is_string($_POST["comment"]) ? $_POST["comment"] : "";
					if(trim($editText) === "") {
						throw new Exception("an edit can't empty a comment", 400);
					}
					$args["comment"] = $editText;
				}
				if(array_key_exists("vote", $_POST)) {
					$args["vote"] = is_string($_POST["vote"]) ? $_POST["vote"] : "";
				}
				$saved = core_editcomment($args);
				header("Location: ".Link::comment($saved));
				exit;
			}
			$editData = core_begineditcomment(array("id" => (int)$id));
			$editText = $editData["comment"];
		} catch(Exception $e) {
			$editError = $e->getMessage();
			// a comment changed somewhere else can be edited again from its
			// new text, keeping this one in the box
			if($e->getCode() == 409) {
				Comment::forget((int)$id);
				$editComment = new Comment((int)$id);
				try {
					$editData = core_begineditcomment(array("id" => (int)$id));
					$editError = "this comment was changed somewhere else since you opened it. it now says what's shown above. save again to replace that with your text";
				} catch(Exception $e2) {
					$editError = $e2->getMessage();
				}
			}
		}
	}

	function body() {
		global $editComment, $editData, $editText, $editError;
		$comment = $editComment;
		$upload = $comment->upload();
?>
<div class="contentbox">
	<div class="heading">edit your comment in <a href="<?= Link::comment($comment) ?>"><?= $upload->htmlFilename() ?></a></div>
	<?php
		// the comments page's tabs, so phones get the bottom bar
		global $activeTab;
		$activeTab = "discussions";
		tabs();
	?>
	<div class="bluebox">
		<?php if($editError) { ?>
			<p><b><?= htmlEscape($editError) ?>.</b></p>
		<?php } ?>
		<?php if($editData || !$editError) { ?>
			<div class="entry"><div class="comment_body"><?= $comment->HTMLcomment() ?></div></div>
		<?php } ?>
		<?php if($editData) { ?>
			<form method="post" action="<?= Link::content("editcomment") ?>" id="comment_form" class="comment_editor">
				<input type="hidden" name="id" value="<?= $comment->id() ?>">
				<input type="hidden" name="revision" value="<?= (int)$editData["revision"] ?>">
				<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>">
				<?php if($editData["comment"] !== "") { ?>
					<p><textarea name="comment" rows="12" cols="64" aria-label="edit your comment"><?= htmlEscape($editText) ?></textarea></p>
				<?php } ?>
				<?php if($editData["vote"]) { ?>
					<p role="radiogroup" aria-label="your vote">
						<?php
							// switching is always fine. taking it back only from a
							// comment with text, or nothing would be left.
							$choices = array("this is good" => "[ this is good ]", "this is bad" => "[ this is bad ]");
							if($editData["comment"] !== "") $choices["novote"] = "no vote";
							foreach($choices as $value => $label) {
						?>
							<label><input type="radio" name="vote" value="<?= $value ?>"<?= $value == $editData["vote"] ? " checked" : "" ?>> <?= $label ?></label>
						<?php } ?>
					</p>
				<?php } ?>
				<?php
					// in the clock the comment times are shown in, the
					// database's, like the edit button (comment_parts.inc)
					$now = mysqli_fetch_row(tmbo_query("SELECT NOW()"))[0];
				?>
				<p>you can save this until <?= date("g:i A", strtotime($now) + (int)$editData["seconds"]) ?>.</p>
				<p><a href="<?= Link::comment($comment) ?>">cancel</a> <input type="submit" value="save"></p>
			</form>
		<?php } else if($editText !== null && $editText !== "" && $upload->canComment()) { ?>
			<p>your text is below. you can post it as a new comment instead.</p>
			<form method="post" action="/offensive/" id="comment_form">
				<input type="hidden" name="c" value="comments">
				<input type="hidden" name="fileid" value="<?= $upload->id() ?>">
				<p><textarea name="comment" rows="12" cols="64" aria-label="your comment"><?= htmlEscape($editText) ?></textarea></p>
				<p><input type="submit" name="submit" value="post as a new comment"> <a href="<?= Link::comment($comment) ?>">back to the thread</a></p>
			</form>
		<?php } else { ?>
			<p><a href="<?= Link::comment($comment) ?>">back to the thread</a></p>
		<?php } ?>
	</div>
</div>
<?php
	}
?>
