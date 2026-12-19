<?php 
	if( ! isset( $activeTab ) ) {
		$activeTab = array_key_exists("c", $_REQUEST) ? $_REQUEST['c'] : "images";
	}


	function tabs() {
		global $activeTab;
?>


<div class="tabs">
	<div class="<?= cssFor('images') ?>"><a href="<?= Link::mainpage() ?>">images</a></div>
	<div class="<?= cssFor('discussions') ?>"><a href="<?= Link::content("discussions") ?>">discussions</a></div>
	<?php /* <div class="<?= cssFor('unread') ?>"><a href="<?= Link::content("unread") ?>">unread</a></div> */ ?>
	<div class="<?= cssFor('hof') ?>"><a href="<?= Link::content("hof") ?>">hall of fame</a></div>	
	<div class="<?= cssFor('audio') ?>"><a href="<?= Link::content("audio") ?>">audio</a></div>	
	<div class="<?= cssFor('yearbook') ?>"><a href="<?= Link::content("yearbook") ?>">yearbook</a></div>	
	<div class="<?= cssFor('search') ?>"><a href="<?= Link::content("search") ?>">search</a></div>
	<?php /* phones reach favorites from the other stuff menu */ ?>
	<div class="<?= cssFor('favorites') ?>"><a href="<?= Link::content("favorites") ?>">favorites</a></div>
	
	<button class="menuButton moreButton <?= cssFor($activeTab) ?>" popovertarget="moreMenu" popovertargetaction="toggle"><?= $activeTab ?></button>
	<button class="menuButton youButton" popovertarget="youMenu" popovertargetaction="toggle">other stuff</button>

	<button class="menuButton unreadButton" popovertarget="unreadMenu" popovertargetaction="toggle">unread</button>
</div>

<div id="moreMenu" class="menu moreMenu" popover>
	<div class="<?= cssFor('images') ?>"><a href="<?= Link::mainpage() ?>">images</a></div>
	<div class="<?= cssFor('discussions') ?>"><a href="<?= Link::content("discussions") ?>">discussions</a></div>
	<?php /* <div class="<?= cssFor('unread') ?>"><a href="<?= Link::content("unread") ?>">unread</a></div> */ ?>
	<div class="<?= cssFor('hof') ?>"><a href="<?= Link::content("hof") ?>">hall of fame</a></div>	
	<div class="<?= cssFor('audio') ?>"><a href="<?= Link::content("audio") ?>">audio</a></div>	
	<div class="<?= cssFor('yearbook') ?>"><a href="<?= Link::content("yearbook") ?>">yearbook</a></div>	
	<div class="<?= cssFor('search') ?>"><a href="<?= Link::content("search") ?>">search</a></div>
	<?php /* desktop reaches the map from the sidebar, which phones hide */ ?>
	<div class="<?= cssFor('map') ?>"><a href="<?= Link::content("map") ?>">map</a></div>
	<div class="<?= cssFor('upload') ?>"><a href="<?= Link::content("upload") ?>">upload</a></div>
</div>

<div id="youMenu" class="menu youMenu" popover>
	<?php
		/* upload is in #moreMenu on phones; the desktop sidebar copy keeps it.
		   phones hide the sidebar's donation box, so this copy links to it. */
		$omitUpload = true;
		$showDonate = true;
		include __DIR__ . '/../content/your_stuff.inc';
	?>
</div>

<div id="unreadMenu" class="menu unreadMenu" popover>
<?php
	/* unread() lives in offensive/assets/unread.inc, which offensive/index.php
		includes, so it is not defined for every entrypoint that includes this
		file (gis/index.php includes tabs.inc but never defines it). Guard rather than fatal, and pass a distinct id so this
		copy does not collide with the one rendered in the sidebar. */
	if(function_exists('unread')) unread('unreadMenu-unread');
?>
</div>

<?php
	}

	function cssFor( $name ) {
		global $activeTab;
		return $name == $activeTab ? "tabon" : "taboff";
	}
?>