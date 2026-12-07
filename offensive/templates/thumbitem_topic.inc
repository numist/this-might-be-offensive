<?php

// sanity
if(!defined("TMBO") || !isset($upload)) {
	if(!defined("TMBO")) {
		set_include_path("../..");
		define("TMBO", true);
	}
	require("offensive/500.php");
}

// a discussion among thumbnails (thumbitem_file.inc). it has no thumbnail,
// so a big comment count bubble stands in for one (styles/grid.css).
?>
<li data-fileid="<?= $upload->id() ?>">
	<a href="<?= Link::thread($upload) ?>" title="started by <?= htmlEscape($upload->uploader()->username()) ?>">
		<span><?= $upload->commentLabel(false) ?></span>
		<span title="<?= htmlEscape($upload->filename()) ?>"><?= $upload->htmlFilename() ?></span>
	</a>
	<?php
	// the thread's latest comment, as in thumbitem_file.inc
	if(isset($latestComment)) latestCommentLines($upload->id(), $latestComment);
	?>
</li>
