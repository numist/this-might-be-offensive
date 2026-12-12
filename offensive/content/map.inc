<?php

	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'offensive/assets/core.inc' );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	

	function start()
	{
		mustLogIn();
	}

	function head()
	{ 	?>
		<?php
		CSS::add("/offensive/js/vendor/leaflet-1.9.4/leaflet.css");
		CSS::add("/offensive/js/vendor/leaflet.markercluster-1.5.3/MarkerCluster.css");
		CSS::add("/styles/grid.css");
		CSS::add("/styles/map.css");
		JS::add("/offensive/js/vendor/leaflet-1.9.4/leaflet.js");
		JS::add("/offensive/js/vendor/leaflet.markercluster-1.5.3/leaflet.markercluster.js");
		JS::add("/offensive/js/vendor/protomaps-leaflet-5.1.0/protomaps-leaflet.js");
		JS::add("/offensive/js/maxxermap.js");
	}

	// great-circle distance in km between two core_getlocation() rows
	function mapDistance($a, $b)
	{
		$p1 = deg2rad($a['latitude']);
		$p2 = deg2rad($b['latitude']);
		$dl = deg2rad($b['longitude'] - $a['longitude']);
		$c = sin($p1) * sin($p2) + cos($p1) * cos($p2) * cos($dl);
		return 6371 * acos(max(-1, min(1, $c)));
	}

	function body()
	{
		global $activeTab;
		$activeTab = "map";

		$edit = isset($_GET['action']) && $_GET['action'] == 'edit';
		$mine = core_getlocation(array("userid" => me()->id()));
		$mine = count($mine) ? $mine[0] : null;
		// name (default), recent (location most recently set or moved) or
		// near (only for maxxers who are on the map themselves)
		$sort = isset($_GET['sort']) ? $_GET['sort'] : 'name';
		if(!in_array($sort, array('recent', 'near')) || ($sort == 'near' && !$mine)) {
			$sort = 'name';
		}

		$maxxers = array();
		foreach(core_getlocation(array()) as $loc) {
			if(me()->squelched($loc['userid'])) continue;
			$loc['km'] = $mine ? mapDistance($mine, $loc) : null;
			$maxxers[] = $loc;
		}
		$byName = fn($a, $b) => strcasecmp($a['username'], $b['username']);
		usort($maxxers, match($sort) {
			'near' => fn($a, $b) => $a['km'] <=> $b['km'],
			// timestamps are 'Y-m-d H:i:s', so they compare as strings
			'recent' => fn($a, $b) => strcmp($b['timestamp'], $a['timestamp']) ?: $byName($a, $b),
			default => $byName,
		});

		$map = Link::content("map");
		?>
	<div class="contentbox">
		<div class="heading">time to do some stalker shit, eh?</div>
		<?php tabs(); ?>
		<div class="bluebox maxxermap">
			<div class="maplayout">
				<div id="map"<?= $edit ? ' data-edit' : '' ?>></div>
				<div class="mapsplit" role="separator" aria-orientation="horizontal" aria-label="map and list size" aria-valuemin="0" aria-valuemax="100" tabindex="0" title="drag to see more of the map or the list" hidden></div>
<?php if($edit) { ?>
				<form class="mapstatus" method="post" action="/offensive/map/user_add.php" autocomplete="off">
					<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>">
					<input type="hidden" name="lat" value="<?= $mine ? htmlEscape($mine['latitude']) : '' ?>">
					<input type="hidden" name="long" value="<?= $mine ? htmlEscape($mine['longitude']) : '' ?>">
					<p><b>click the map to put yourself there</b>, or drag your pin. it's saved to about 10 km, so nobody finds your house. probably.</p>
					<p>
						<button type="button" id="map_locate" hidden>use my current location</button>
						<a class="button" href="<?= $map ?>">cancel</a>
						<button type="submit" id="map_save" disabled>save</button>
						<output for="map_locate"></output>
					</p>
				</form>
<?php if($mine) { ?>
				<form class="mapstatus" method="post" action="/offensive/map/user_delete.php">
					<input type="hidden" name="csrf" value="<?= htmlEscape(csrfToken()) ?>">
					<p>or <button type="submit" class="linkbutton">take me off the map</button></p>
				</form>
<?php } ?>
<?php } else { ?>
				<p class="mapstatus"><a class="button" href="<?= $map ?>&amp;action=edit">set my location</a></p>
<?php } ?>
				<section class="maxxerlist" aria-label="maxxers on the map">
					<header>
						<input type="search" placeholder="find a maxxer" aria-label="find a maxxer" hidden>
						<label hidden><input type="checkbox" switch checked> filter to current map view</label>
<?php
		$sorts = array(
			'name' => array('name', $map),
			'recent' => array('recently updated', $map.'&sort=recent'),
		);
		if($mine) $sorts['near'] = array('near me', $map.'&sort=near');
?>
						<div>
							<p><?= count($maxxers) ?> maxxers seen this year</p>
							<?= listOptions(null, null, null, $sorts, $sort) ?>
						</div>
					</header>
					<ol>
<?php foreach($maxxers as $loc) {
		$self = $loc['userid'] == me()->id(); ?>
						<li data-userid="<?= htmlEscape($loc['userid']) ?>" data-lat="<?= htmlEscape($loc['latitude']) ?>" data-lon="<?= htmlEscape($loc['longitude']) ?>"<?= $self ? ' data-self' : '' ?>>
							<a href="<?= Link::user($loc['userid']) ?>" title="<?= htmlEscape($loc['username']) ?>"><?= htmlEscape($loc['username']) ?></a>
<?php if($sort == 'recent') { ?>
							<time datetime="<?= htmlEscape($loc['timestamp']) ?>"><?= time_ago($loc['timestamp']) ?> ago</time>
<?php } else if($loc['km'] !== null) { ?>
							<span><?= $self ? 'you' : number_format($loc['km']).' km' ?></span>
<?php } ?>
						</li>
<?php } ?>
					</ol>
					<p hidden>nobody here. zoom out or move the map.</p>
				</section>
			</div>
		</div>
	</div>
<?php
	}
?>