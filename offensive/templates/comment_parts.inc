<?php
// Helpers for comment.inc. Kept in their own file because comment.inc is
// require()d once per comment; declaring functions there redeclares them
// (fatal) on the second comment. This file is loaded via require_once.

// $edit_seconds > 0 adds the author's edit button, open for that long.
function commentMeta ($comment, &$numgood, &$numbad, $edit_seconds = 0) {
	$ts = strtotime($comment->timestamp());
?>
	<header class="comment_meta">
		<?= $comment->commenter()->htmlUsername() ?>
		<?php commentVotes($comment, $numgood, $numbad); ?>
		<?php if($edit_seconds > 0) commentEditForm($comment, $edit_seconds); ?>
		<?php if($comment->edited()) {
			$edited = strtotime($comment->edited());
			?><a class="edited" href="<?= Link::content("commenthistory") ?>&amp;id=<?= $comment->id() ?>" data-history title="edited <?= htmlEscape($comment->edited()) ?>, see what it said before"><span class="timestamp">edited</span></a><?php
		} ?>
		<a href="<?= Link::comment($comment) ?>"><time class="timestamp"<?php if($ts) { ?> datetime="<?= date('c', $ts) ?>"<?php } ?>><?= $comment->timestamp() ?></time></a>
	</header>
<?php
}

// the vote and the tmbo/repost flags, shown beside the username in
// commentMeta(). $numgood/$numbad are running tallies shared across the
// comment loop, so they're taken by reference.
function commentVotes ($comment, &$numgood, &$numbad) {
	$thevote = $comment->vote();
	if($thevote) {
		$numgood += ($thevote == 'this is good') ? 1 : 0;
		$numbad += ($thevote == 'this is bad') ? 1 : 0;
	}
	$tmbo = $comment->tmbo() == 1;
	$tiar = $comment->tiar() == 1;

	if($thevote || $tmbo || $tiar) {
?>
		<span class="comment_votes">
			<?php if($thevote) { ?><span title="+<?= $numgood ?> -<?= $numbad ?>" class="vote <?= strpos($thevote, 'good') > 0 ? 'good' : 'bad' ?>"><span>[ <?= $thevote ?> ]</span></span><?php } ?>
			<?php if($tmbo) { ?><span class="vote tmbo"><span>[ this might be offensive ]</span></span><?php } ?>
			<?php if($tiar) { ?><span class="vote tiar"><span>[ this is a repost ]</span></span><?php } ?>
		</span>
<?php
	}
}

// the author's edit button: a form, because opening the editor starts an
// edit session, which no prefetch or link scanner should do. it works
// without javascript (content/editcomment.inc), and offensive/js/
// commentedit.js turns it into a countdown that edits in place.
function commentEditForm ($comment, $seconds) {
	// in the clock the comment times are shown in, the database's
	$until = strtotime($comment->modified()) + commentEditWindow();
	if(commentEditMaxAge() > 0) {
		$until = min($until, strtotime($comment->timestamp()) + commentEditMaxAge());
	}
?><form class="comment_edit" method="post" action="<?= Link::content("editcomment") ?>"><input type="hidden" name="id" value="<?= $comment->id() ?>"><input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"><button type="submit" class="linkbutton">edit (until <?= date("g:i A", $until) ?>)</button></form><?php
}
