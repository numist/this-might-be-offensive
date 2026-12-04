<?php
// this code grabs all the different pieces of user info that we'd like to
// show on a google infowindow.

set_include_path("../..");
require_once( 'offensive/assets/header.inc' );
require_once( "offensive/assets/activationFunctions.inc" );
require_once( 'admin/mysqlConnectionInfo.inc' );
if(!isset($link) || !$link) $link = openDbConnection();
require_once("offensive/assets/functions.inc");
require_once("offensive/assets/classes.inc");

// authentication
mustLogIn(array("prompt" => "http",
                "token" => null));

$user = (isset($_GET['user']) && is_intger($_GET['user'])) ? $_GET['user'] : "";
if($user == "") trigger_error("no user argument", E_USER_ERROR);

$user = new User($user);
$avatar = $user->yearbook();

if($avatar == false) {
	// show a default image if there is no thumbnail
	$thumb = "<img src='/tmbologo.gif' width='50' height='33' />";
} else {
	if(strlen($avatar->thumb())) {
		$info = getimagesize($avatar->thumb());
	}
	
	// XXX: this could do with some filtering.
	$thumb = "<a href='".Link::upload($avatar)."' target='_blank'><img src='" . $avatar->thumbURL() . "' ".(is_array($info) ? $info[3] : "")." border='0' /></a>";
}

$referer = $user->referred_by();
$refer = "";

if($referer) {
	if($referer->location()) {
		$refer = $user->username()." was invited by <a href='javascript:maxxerMap.posseClick(".$referer->id().");'>"
		         .$referer->username()."</a>";
	} else {
		$refer = $user->username()." was invited by ".$referer->username();
	}
}

// when they last loaded a page, as on their profile
$seen = $user->timestamp();
$seen = $seen ? "last seen <time datetime='".htmlEscape($seen)."' title='".date("F j, Y", strtotime($seen))."'>"
                .time_ago($seen)." ago</time>" : "";

// we have all the info, render.
?>
<div style="overflow: hidden;">
	<div>
		<table>
			<tr>
				<td><?= $thumb ?></td>
				<td><h2><a style="text-decoration: none;" href="<?= Link::user($user) ?>">&nbsp;&nbsp;<?= $user->username() ?></a></h2></td>
			</tr>
		</table>
<?php foreach(array($refer, $seen) as $line) if($line) { ?>
		<p><?= $line ?></p>
<?php } ?>
	</div>
</div>
