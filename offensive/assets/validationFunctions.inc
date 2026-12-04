<?php
	require_once( "offensive/classes/statusMessage.inc" );
	require_once( "offensive/assets/functions.inc" );

	// structure only.  the character set is narrow enough that a passing address
	// is safe as a mail() recipient: no spaces, commas or line breaks.
	function isValidEmailFormat( $email ) {
		return preg_match( '/^[a-zA-Z0-9-_\.]+\@[a-zA-Z0-9-_\.]+\.[a-zA-Z0-9-_\.]+$/D', (string)$email ) > 0;
	}

	function isValidEmail( $email ) {
	
		$valid = isValidEmailFormat( $email ) && strpos( $email, "mailinator.com" ) == false;
	
		if( ! $valid ) {
			return new statusMessage( false, "The email address provided is invalid, either because it contains structural errors or is from an unsupported provider (mailinator, etc)." );
		}
	
		// Include, and check we've got a connection to the database.
		require_once( 'admin/mysqlConnectionInfo.inc' );
		if(!isset($link) || !$link) $link = openDbConnection();

		$sql = "SELECT count(*) AS theCount FROM users WHERE email = '" . sqlEscape( $email ) . "'";
		$result = tmbo_query( $sql );
		$row = mysqli_fetch_assoc( $result );
		if( $row['theCount'] > 0 ) {
			return new statusMessage( false, "An account with that email address already exists." );
		}
		return new statusMessage( true, "" );
	}
	
	function isValidUsername( $uName ) {
		// This function must not allow any strings that can be used for SQL injection!
		return preg_match( "/^[a-z0-9_\-\.]+$/i", $uName );
	}
	
	// the one password rule, shared by registration, the settings change form and
	// the reset form. callers pass the password through passwordInput() first.
	define( "PASSWORD_MIN_LENGTH", 8 );

	// the rule as shown beside the password fields.
	function passwordRequirement() {
		return PASSWORD_MIN_LENGTH . " characters minimum; not your username.";
	}

	// the errors passwordProblem() can return. each restates part of the rule,
	// so a form showing one of them leaves out the passwordRequirement() hint.
	define( "PASSWORD_TOO_SHORT", "Passwords need at least " . PASSWORD_MIN_LENGTH . " characters." );
	define( "PASSWORD_IS_USERNAME", "Passwords can't be your username." );

	function isPasswordRuleError( $message ) {
		return in_array( $message, array( PASSWORD_TOO_SHORT, PASSWORD_IS_USERNAME ), true );
	}

	// null if the password is acceptable, otherwise the error to show.
	// characters, not bytes, so the count matches the fields' minlength.
	function passwordProblem( $pw, $username ) {
		$pw = (string)$pw;
		if( mb_strlen( $pw, "UTF-8" ) < PASSWORD_MIN_LENGTH ) {
			return PASSWORD_TOO_SHORT;
		}
		if( strcasecmp( $pw, (string)$username ) == 0 ) {
			return PASSWORD_IS_USERNAME;
		}
		return null;
	}

?>
