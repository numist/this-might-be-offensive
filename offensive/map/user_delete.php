<?php
// this should move to some api call

set_include_path("../..");

// set up the normal TMBO environment
require_once( 'offensive/assets/header.inc' );
require_once( "offensive/assets/activationFunctions.inc" );
require_once( 'admin/mysqlConnectionInfo.inc' );
if(!isset($link) || !$link) $link = openDbConnection();
require_once("offensive/assets/functions.inc");
        
// authentication
mustLogIn(array("prompt" => "http",
                "token" => null));

// a state change: refuse anything but a same-session POST so other sites can't
// delete people's pins with an <img> or a link.
if($_SERVER['REQUEST_METHOD'] != 'POST' || !csrfValid()) {
	trigger_error("rejected a map location removal without POST and a valid csrf token", E_USER_ERROR);
}

// users can only remove their own location.
$user = me()->id();

$sql = "DELETE FROM maxxer_locations WHERE userid='$user'";
$result = tmbo_query( $sql );

// a plain form post (no JS, or the edit page's save) goes back to the map
header("Location: ".Link::content("map"), true, 303);
?>