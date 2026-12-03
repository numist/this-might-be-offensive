<?php

// the JSON list of every maxxer shown on the map. clustering happens in the
// browser (offensive/js/maxxermap.js).

set_include_path("../..");

require_once( 'offensive/assets/header.inc' );
require_once( "offensive/assets/activationFunctions.inc" );
require_once( 'admin/mysqlConnectionInfo.inc' );
if(!isset($link) || !$link) $link = openDbConnection();
require_once("offensive/assets/functions.inc");

// authentication
mustLogIn(array("prompt" => "http",
                "token" => null));

// filter users by these criteria
$filter = "AND u.account_status != 'locked' AND u.timestamp > DATE_SUB( NOW(), INTERVAL 12 MONTH )";

// now create the JSON file
header("Content-type: application/json");
$data = array(
	'markers'  => array(),
	'members'  => 0
);

foreach(sql_get_markers() as $marker) {
	$data['markers'][] = array(
		'user'   => htmlEscape($marker['username']),
		'userid' => htmlEscape($marker['userid']),
		'lat'    => $marker['x'],
		'lon'    => $marker['y'],
	);
}
$data['members'] = count($data['markers']);

echo json_encode($data);

function sql_get_markers() {

	global $link;
	global $filter;
	$markers = array();

	$query = "SELECT map.userid, u.username,
	                 map.x, map.y
	          FROM maxxer_locations map, users u
						WHERE map.mapversion = 'google' AND map.userid = u.userid $filter
						ORDER BY u.username";

	$result = mysqli_query($link, $query);
	if (!$result) {
	    die('Invalid query: ' . mysqli_error($link));
	}

	while ($row = @mysqli_fetch_assoc($result)) {
	  	if(!me()->squelched($row["userid"])) {
		    array_push($markers, $row);
    	}
	}
	return($markers);
}


?>
