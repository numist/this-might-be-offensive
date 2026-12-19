<div class="contentbox">
	<div class="heading">your stuff:</div>
	<div class="bluebox">
		<p>hi <b><?= me()->htmlUsername() ?></b>!</p>

		<?php if(empty($omitUpload)) { ?>
		<p><a href="<?= Link::content("upload") ?>">upload</a></p>
		<?php } ?>

		<p><a href="<?= Link::content("subscriptions") ?>">subscribed threads</a></p>

		<p><a href="<?= Link::content("favorites") ?>">favorites</a></p>

		<p><a href="<?= Link::content("settings") ?>">settings</a></p>

		<?php if(!empty($showDonate)) { ?>
		<p><a href="https://buymeacoffee.com/rayhatfield">buy ray a coffee</a></p>
		<?php } ?>

		<?php /* POST, so a link preview or prefetch can't log anyone out */ ?>
		<form method="post" action="/offensive/logout.php">
			<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>"/>
			<p><button type="submit" class="linkbutton">log out</button></p>
		</form>
	</div>
</div>
