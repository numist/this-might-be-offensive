<?php

	require_once( 'offensive/assets/tabs.inc' );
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
		CSS::add("/styles/map.css");
		JS::add("/offensive/js/vendor/leaflet-1.9.4/leaflet.js");
		JS::add("/offensive/js/vendor/leaflet.markercluster-1.5.3/leaflet.markercluster.js");
		JS::add("/offensive/js/vendor/protomaps-leaflet-5.1.0/protomaps-leaflet.js");
		JS::add("/offensive/js/maxxermap.js");
	}

	function body()
	{
		?>
	<div class="contentbox">
		<div class="heading">
			long time no see. do YOU know where YOUR maxxers are?
		</div><?php
		
		global $activeTab;
		$activeTab = "map";
		tabs();
		
		$edit = (isset($_GET['action']) && ($_GET['action'] == 'edit')) ? true : false;
		$userid = me()->id();
?>
		<div id="map"></div>
<?php if(!$edit) {?>
		<div id="sidebar"></div>
<?php } else { ?>
		<div id="sidebar">
			<button type="button" id="map_locate" hidden>use my current location</button>
		</div>
<?php } ?>
		<div id="map_edit"><b><a href="<?= Link::content("map").($edit ? '">Back' : '&action=edit">Add/Edit') ?></a></b></div>
		<script>
			var mapEdit = <?= $edit ? 'true' : 'false' ?>;
			var mapCsrf = <?= json_encode(csrfToken()) ?>;
		</script>
	</div>
		
<?php
	}
?>