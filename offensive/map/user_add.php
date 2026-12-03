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

// users can only change their own location.
$user = me()->id();

$lat = (isset($_GET['lat']) && is_numeric($_GET['lat'])) ? $_GET['lat'] : "";
if($lat == "") trigger_error("no latitude set", E_USER_ERROR);

$long = (isset($_GET['long']) && is_numeric($_GET['long'])) ? $_GET['long'] : "";
if($long == "") trigger_error("no longitude set", E_USER_ERROR);

// store about 10 km of precision (0.1 degree), enough to find a maxxer's city
// and too little to find their house.
$sql = "REPLACE INTO maxxer_locations (userid, x, y, mapversion) VALUES( $user, ROUND($lat, 1), ROUND($long, 1), 'google' )";
$result = tmbo_query( $sql );

?>
