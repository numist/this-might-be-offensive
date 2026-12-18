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
				<?= thumbImg($upload, $upload->largeThumbURL(), ' alt=""') ?>
				<?php if($upload->type() == "avatar") { /* a yearbook photo's title is whose it is */ ?>
				<span><?= htmlEscape($upload->uploader()->username()) ?></span>
				<?php } else { ?>
				<span title="<?= htmlEscape($upload->filename()) ?>"><?= $upload->htmlFilename() ?></span>
				<?php } ?>
			</a>
			<?= favoriteCount($upload) ?>
		</div>
		<div>
			<span class="score">
				<a href="<?= Link::thread($upload) ?>" title="<?= $upload->timestamp() ?>"><?= $upload->commentLabel(); ?></a>
			</span>
		</div>
  </div>
</li>
