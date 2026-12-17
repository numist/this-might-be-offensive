<?php

// sanity
if(!defined("TMBO") || !isset($upload)) {
	if(!defined("TMBO")) {
		set_include_path("../..");
		define("TMBO", true);
	}
	require("offensive/500.php");
}

// with class or without?
if(isset($css) && substr($css, 0, 1) != " ") {
	$row_class = " ".$css;
} else {
	assert('!isset($css)');
	$row_class = "";
}

// a yearbook photo's title is whose it is; its filename means nothing
$avatar = $upload->type() == "avatar";

?>
<li data-fileid="<?= $upload->id() ?>"<?= PickupLink::rowAttr($upload) ?>>
  <div class="col<?= $row_class ?>">
    <a href="<?= Link::upload($upload).(isset($ctxQuery) ? $ctxQuery : "") ?>"><?= $avatar ? htmlEscape($upload->uploader()->username()) : $upload->htmlFilename() ?></a>
    <?php if(!file_exists($upload->file())) { echo "(expired)"; } ?>
  </div>
  <div class="col<?= $row_class ?>">
    <span class="score">
      <a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"
        ><?= $upload->commentLabel(); ?></a
      >
    </span>
  </div>
  <time datetime="<?= $upload->timestamp() ?>">uploaded <?= $avatar ? "" : "by ".htmlEscape($upload->uploader()->username())." " ?><?= time_ago($upload->timestamp()) ?> ago<?php if($favorites = favoriteCountText($upload)) echo " · $favorites"; ?></time>
  <?php
  // the thread's latest comment, where the list is about comments
  // (latestTextComment()). the page sets this for every row, or never.
  if(isset($latestComment)) latestCommentLines($upload->id(), $latestComment);
  ?>
</li>
