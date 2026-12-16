<?php
	set_include_path("..");
	require_once( 'offensive/assets/header.inc' );
	require_once( 'offensive/classes/assets.inc' );
	require_once( "offensive/assets/activationFunctions.inc" );
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	
	$message = "There was a problem with your request.";	
	
	$id = id_from_hash( $_REQUEST[ $hash_param_key ] );
	
	$sql = "SELECT username,email,account_status from users where userid=$id";
	
	$result = tmbo_query( $sql );
	
	if( mysqli_num_rows( $result ) == 1 ) {
		
		$row = mysqli_fetch_assoc( $result );
		
		$email = $row['email'];
		$username = $row['username'];		
		
		$rehash = tmbohash( $id + 0, $email . tmbo_secret("activation_salt") );

		if( tmbo_hash_equals( $rehash, $_REQUEST[ $hash_param_key ] ) ) {
			$sql = "UPDATE users SET timestamp = timestamp, account_status='normal' WHERE userid=$id AND account_status='awaiting activation' limit 1";
			tmbo_query( $sql );
			if( mysqli_affected_rows($link) == 1 ) {
				$message = "Your account is now active. <a href=\"./\">Click here</a> to log in.";
			}
		}		
	}
	
?>


<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN"
		"http://www.w3.org/TR/1999/REC-html401-19991224/loose.dtd">
<html>
<head>
	<title></title>
	<?php include 'includes/meta.inc'; ?>
	<?php
	CSS::add("/styles/theme.css");
	if(getenv('TMBO_ENV') === 'development') {
		CSS::add("/styles/theme.dev.css");
	}
	CSS::add("/styles/filepilestyle.css");
	// these were @imported by oldskool.css, which left them without a cache-busting
	// version string; link them directly so edits reach browsers immediately.
	CSS::add("/styles/main_nav.css");
	CSS::add("/styles/grid.css");
	CSS::add("/styles/oldskool.css");
	CSS::emit();
	?>

	<style type="text/css">
		.vote, label {
			font-weight:bold;
			font-size:9px;
		}
		
		#content {
			margin-left:auto;
			margin-right:auto;
			text-align:left;
			line-height: 15px;
			width:771px;
		}
		
		#rightcol {
			width:584px;
			float:left;
			margin-right: auto;
			margin-left: 0px;
		}
		
	</style>

</head>


<body>

<div id="content">

	<div id="titleimg"><a href="./"><img src="graphics/offensive.gif" alt="[ this might be offensive ]" id="this_might_be_offensive" width="285" height="37" border="0"></a></div>


	<div id="leftcol">

		<div class="contentbox">
			<div class="heading">bandwidth isn't free:</div>
			<div class="bluebox">
				<p>help keep this thing running. please make a small donation to help pay for bandwidth.</p>
				<p><a href="https://buymeacoffee.com/rayhatfield"><img src="graphics/buymeacoffee.svg" alt="" width="22" height="32">
					<span>buy ray a coffee<br/><small>card, apple pay or google pay</small></span></a></p>
				<p>or donate via paypal: <a href="https://www.paypal.com/cgi-bin/webscr?cmd=_xclick&amp;business=bandwidth%40thismight.be&amp;item_name=%5B+this+might+be+offensive+%5D+bandwidth&amp;no_shipping=1&amp;no_note=1&amp;currency_code=USD">once</a>&nbsp;•&nbsp;<a href="<?= Link::content("ppsub") ?>">monthly</a></p>
		
			</div>
		</div>
	
	</div>
	<div id="rightcol">


	<div class="contentbox">
		<div class="heading">account activation</div>
		<div class="bluebox" style="text-align:left">	
			<div class="entry">
			
				<?php echo $message ?>
			
			</div>	
		</div>
	</div>

</div>

</body>
</html>