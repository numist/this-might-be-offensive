<?php
	set_include_path("..");
	require_once( 'offensive/assets/header.inc' );
	require_once( 'offensive/assets/functions.inc' );

	if(login()) {
		header( "Location: ./" );
		exit;	
	}

	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	
	require_once( "offensive/assets/activationFunctions.inc" );
	require_once( "offensive/assets/validationFunctions.inc" );	
	require_once( "offensive/classes/statusMessage.inc" );

	$message = null;
	$username = isset($_POST['howsername']) ? trim( $_POST['howsername'] ) : "";
	$password = passwordInput( isset($_POST['password']) ? $_POST['password'] : "" );
	$password2 = passwordInput( isset($_POST['password2']) ? $_POST['password2'] : "" );
	$referralcode = isset($_POST['referralcode']) ? trim( $_POST['referralcode'] ) : "";
	
	$accountCreated = false;
	if( $username != "" ) {		
		$message = handleAccountRequest();
	}

	function handleAccountRequest() {
		
		global $username, $password, $password2, $referralcode, $accountCreated;
		
		$message = null;
		
		$emailValidation = isValidEmail( $_REQUEST['email'] );
		
		if( ! $emailValidation->status ) {
			return $emailValidation;
		}
		
		if( !isValidUsername( $username ) ) {
			return new statusMessage( false, "Usernames may only contain letters, numbers, underscores, periods and dashes." );
		}
		$problem = passwordProblem( $password, $username );
		if( $problem !== null ) {
			return new statusMessage( false, $problem );
		}
		if( $password !== $password2 ) {
			return new statusMessage( false, "The passwords don't match." );
		}

		$result = createAccount( $username, $password, $referralcode );
		if( $result == "OK" ) {
			$message = new statusMessage( true, "Account created." );
			$accountCreated = true;
		} else {
			$message = new statusMessage( false, $result );
		}

		return $message;
	
	}


	
	function getReferrerId( $refcode ) {

		$sql = "SELECT * FROM referrals WHERE referral_code = '".sqlEscape($refcode)."' LIMIT 1";
		$result = tmbo_query( $sql );
		if( mysqli_num_rows( $result ) == 1 ) {
			$row = mysqli_fetch_assoc( $result );
			return $row['userid'];
		}

		return -1;

	}


	function createAccount( $uName, $pw, $referral ) {


		global $link;
	
		$returnMessage = "OK";
		
		$referrerId = -1;
		if( $referral != "" ) {
			$referrerId = getReferrerId( $referral );
		} else if( isOpenRegistration() ) {
			$referrerId = 0;
		}
	
		if( $referrerId == -1 ) {
			return "Invalid referral code.";
		}

	    $query = "SELECT count(*) AS theCount FROM users WHERE username = '" . $uName . "'";

	    $result = tmbo_query($query);

		// get the results of the query as an associative array, indexed by column name
		$row = mysqli_fetch_array( $result, MYSQLI_ASSOC );
		
		if( $row['theCount'] == 0 ) {
			
            $encrypted_pw = sqlEscape( passwordHash( $pw ) );
		
			$query = "INSERT INTO users (username,password,email,created,ip,referred_by) VALUES ( '" . $uName . "','" . $encrypted_pw . "', '" . sqlEscape($_POST['email']) . "', now(), '" . sqlEscape($_SERVER['REMOTE_ADDR']). "', $referrerId )";
			tmbo_query($query); 

			$result = tmbo_query("SELECT userid,account_status from users where username = '$uName'"); 
			$row = mysqli_fetch_assoc( $result );
			assert($row['account_status'] == 'awaiting activation');			
			$activationMessage = activationMessageFor( $row['userid'], $_POST['email'] );
			
			mail( $_POST['email'], "[ this might be offensive ] account activation", "$activationMessage", "From: offensive@thismight.be (this might be offensive)");
			
			/* this query not changed to tmbo_query
			 * because it should be non-fatal if the query fails. */
			mysqli_query($link, "DELETE FROM referrals WHERE referral_code = '$referral' AND userid=$referrerId LIMIT 1" ) or trigger_error(mysqli_error($link), E_USER_WARNING);
#			mail( "ray@mysocalled.com", "[" . $_SERVER["REMOTE_ADDR"] . "] - [ this might be offensive ] account created: $uName", $_POST['email'], "From: offensive@thismight.be (this might be offensive)");
		} else {
		 	$returnMessage = "The username you've chosen, \"" . $uName . "\", is not available.";
		}
		
    	return $returnMessage;
	}

?>

<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN"
        "http://www.w3.org/TR/1999/REC-html401-19991224/loose.dtd">
<html>
<head>
	<title></title>
	<?php include 'includes/meta.inc'; ?>
	<meta name="generator" content="BBEdit 6.0.2">

	<link rel="stylesheet" type="text/css" href="/includes/style.css">
	<link rel="stylesheet" type="text/css" href="/styles/sparse.css"/>

	<script language="javascript">
		function setFocus() {
			if( document.forms[0] ) {
				document.forms[0].elements[0].focus();
			}
		}
		
		function checkPasswords() {
			if( document.forms["newaccount"].password.value != document.forms["newaccount"].password2.value ) {
				alert( "Password fields do not match." );
				document.forms["newaccount"].password.value = "";
				document.forms["newaccount"].password2.value = "";
				document.forms["newaccount"].password.focus();
				return false;
			} else {
				return true;
			}
		}
	</script>
	
	
	
</head>



<body>


<table border="0" cellpadding="0" cellspacing="0" height="400" width="100%">
	<tr>
		<td valign="center" height="100%" align="center">

			<p>

			<?php if( ! $accountCreated ) { ?>
				<span class="small" >
					<div style="max-width:400px;margin-bottom:12px;"><?= $message != null ? $message->message : "" ?></div>
					<form name="newaccount" action="<?php echo $_SERVER['SCRIPT_NAME']?>" method="post" onSubmit="return checkPasswords()" method="post">
						<table>
							<tr>
								<td class="label">desired username:</td>
								<td><input type="text" name="howsername" size="20" value="<?php echo htmlEscape($username)?>"/></td>
							</tr>
							<tr>
								<td class="label">password:</td>
								<td><input type="password" name="password" size="20" minlength="<?= PASSWORD_MIN_LENGTH ?>" autocomplete="new-password" aria-describedby="password_rule" required/></td>
							</tr>
							<tr>
								<td class="label">repeat password:</td>
								<td><input type="password" name="password2" size="20" minlength="<?= PASSWORD_MIN_LENGTH ?>" autocomplete="new-password" aria-describedby="password_rule" required/></td>
							</tr>
							<?php if( $message == null || !isPasswordRuleError( $message->message ) ) { ?>
							<tr>
								<td></td>
								<td id="password_rule"><?= htmlEscape(passwordRequirement()) ?></td>
							</tr>
							<?php } ?>
							<tr>
								<td class="label">email:</td>
								<td><input type="text" name="email" size="20" value="<?= isset($email) ? $email : "" ?>"/></td>
							</tr>
							<tr>
								<td class="label">referral code<?= isOpenRegistration() ? " (if you have one)" : "" ?>:</td>
								<td><input type="text" name="referralcode" size="20" value="<?php echo htmlEscape($referralcode)?>"/></td>
							</tr>
							<tr>
								<td colspan="2" class="submitcell">
									<input type="submit" class="button" value="register"/>
								</td>
							</tr>
						</table>
					</form>
				</span>
			<?php
				}
				else {
			?>
				<div class="normal">
					Thanks for registering!<br/>
					An email has been sent to you with instructions on how to activate your account.
				</div>

			<?php
				}
			?>

			</p>

		</td>
	</tr>
</table>
	
<?php include '../includes/footer.txt' ?>

</body>


</html>
