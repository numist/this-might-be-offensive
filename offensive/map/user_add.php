<?php
// this should move to some api call.
set_include_path("../..");

require_once( 'offensive/assets/header.inc' );
require_once( "offensive/assets/activationFunctions.inc" );
require_once( 'admin/mysqlConnectionInfo.inc' );
if(!isset($link) || !$link) $link = openDbConnection();
require_once("offensive/assets/functions.inc");
        
// authentication
mustLogIn(array("prompt" => "http",
                "token" => null));

// a state change: refuse anything but a same-session POST so other sites can't
// move people's pins with an <img> or a link.
if($_SERVER['REQUEST_METHOD'] != 'POST' || !csrfValid()) {
	trigger_error("rejected a map location change without POST and a valid csrf token", E_USER_ERROR);
}

// users can only change their own location.
$user = me()->id();

$lat = (isset($_POST['lat']) && is_numeric($_POST['lat'])) ? $_POST['lat'] : "";
if($lat == "") trigger_error("no latitude set", E_USER_ERROR);

$long = (isset($_POST['long']) && is_numeric($_POST['long'])) ? $_POST['long'] : "";
if($long == "") trigger_error("no longitude set", E_USER_ERROR);

// store about 10 km of precision (0.1 degree), enough to find a maxxer's city
// and too little to find their house.
$sql = "REPLACE INTO maxxer_locations (userid, x, y, mapversion) VALUES( $user, ROUND($lat, 1), ROUND($long, 1), 'google' )";
$result = tmbo_query( $sql );

// a plain form post (no JS, or the edit page's save) goes back to the map
header("Location: ".Link::content("map"), true, 303);
?>