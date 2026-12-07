<?php

// sanity
if(!defined("TMBO") || !isset($upload)) {
	if(!defined("TMBO")) {
		set_include_path("../..");
		define("TMBO", true);
	}
	require("offensive/500.php");
}

?>
<li data-fileid="<?= $upload->id() ?>"<?= PickupLink::rowAttr($upload) ?>>
  <div class="thumbcontainer">
		<div>
			<a href="<?= Link::upload($upload).(isset($ctxQuery) ? $ctxQuery : "") ?>"
				title="uploaded by <?= htmlEscape($upload->uploader()->username()) ?>">
				<img name="th<?= $upload->id()?>"
						 class="<?php
						 if ($upload->is_nsfw()) echo "nsfw ";
						 if ($upload->is_tmbo()) echo "tmbo ";
						 if ($upload->is_bad()) echo "bad ";
						 ?>"
						 src="<?= $upload->largeThumbURL() ?>"
						 alt="">
				<?php if($upload->type() == "avatar") { /* a yearbook photo's title is whose it is */ ?>
				<span><?= htmlEscape($upload->uploader()->username()) ?></span>
				<?php } else { ?>
				<span title="<?= htmlEscape($upload->filename()) ?>"><?= $upload->htmlFilename() ?></span>
				<?php } ?>
			</a>
		</div>
		<div>
			<span class="score">
				<a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel(); ?></a>
			</span>
		</div>
  </div>
  <?php
  // the thread's latest comment, where the list is about comments
  // (latestTextComment()). the page sets this for every row, or never.
  if(isset($latestComment)) latestCommentLines($upload->id(), $latestComment);
  ?>
</li>
