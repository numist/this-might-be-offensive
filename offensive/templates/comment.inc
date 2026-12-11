<?php

// sanity
if(!defined("TMBO") || !isset($comment)) {
	if(!defined("TMBO")) {
		set_include_path("../..");
		define("TMBO", true);
	}
	require("offensive/500.php");
}

$commenter = $comment->commenter();
global $numgood, $numbad;

require_once("offensive/templates/comment_parts.inc");

?>

<article id="<?= $comment->id() ?>" class="entry u<?php echo $commenter->id();
	if($comment->vote() == "this is good") echo " tig";
	if($comment->vote() == "this is bad") echo " tib";
	if($comment->tiar()) echo " tiar";
	if($comment->tmbo()) echo " tmbo";
	if(strlen($comment->text())) echo " comment"; ?>"
	<?php if(!empty($collapsible)) { ?>data-collapsible<?php } ?>
	<?php if(($edit_seconds = $comment->editSecondsLeft()) > 0) { ?>data-edit-seconds="<?= $edit_seconds ?>"<?php } ?>
	<?php if(isset($css) && $css !== '') { ?>style="<?= $css ?>"<?php } ?>>

	<div class="comment_body"><?= $comment->HTMLcomment(true); ?></div>

	<?php
	// the edit button is only for the author, so only in pages rendered for
	// the viewer ($viewer_controls, set by comments.inc), never in the html
	// that goes out to everyone over the realtime socket (api_data()).
	commentMeta($comment, $numgood, $numbad,
	            !empty($viewer_controls) && me() && $commenter->id() == me()->id() ? $edit_seconds : 0); ?>

</article>

