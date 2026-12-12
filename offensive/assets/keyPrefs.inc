<?php
/* keyboard shortcut preferences (key_next, key_good and the rest of
 * $key_options in offensive/data/keynav.inc).
 *
 * each is stored as a PHP-serialized array of ints, one key code per binding
 * (settings.inc stored them as digit strings until August 2026, and those are
 * still read):
 * the low byte is the key code and the bits above it are the KEY_* modifier
 * flags. the format stays serialized so API clients that read these prefs keep
 * working.
 *
 * users can set these prefs to any string through setPref.php and the API, so
 * nothing here may unserialize objects: keyPrefDecode() refuses them, and
 * User::setPref() refuses a key_* value that doesn't decode. */

// every modifier flag in keynav.inc set over a full key code (0x1FFF).
const KEY_PREF_MAX_CODE = 0x1FFF;
// more bindings than any action needs, and a cap on what unserialize reads.
const KEY_PREF_MAX_CODES = 32;
const KEY_PREF_MAX_LENGTH = 1024;

/* is $name one of the keyboard shortcut prefs? */
function isKeyPref($name)
{
	return is_string($name) && strncmp($name, "key_", 4) === 0;
}

/* the key codes stored in a key_* pref, as an array of ints, or null when
 * $value isn't a serialized array of key codes. an empty or unset pref is
 * an empty array. */
function keyPrefDecode($value)
{
	if($value === null || $value === false || $value === "") return array();
	if(!is_string($value) || strlen($value) > KEY_PREF_MAX_LENGTH) return null;
	// only arrays; no objects of any class.
	if(strncmp($value, "a:", 2) !== 0) return null;

	$codes = @unserialize($value, array("allowed_classes" => false));
	if(!is_array($codes) || count($codes) > KEY_PREF_MAX_CODES) return null;

	$out = array();
	foreach($codes as $code) {
		// older prefs hold digit strings ("83"), not ints.
		if(is_string($code) && ctype_digit($code) && strlen($code) <= 5) $code = (int)$code;
		if(!is_int($code) || $code < 0 || $code > KEY_PREF_MAX_CODE) return null;
		$out[] = $code;
	}
	return $out;
}

/* serializes key codes for a key_* pref. */
function keyPrefEncode($codes)
{
	$out = array();
	foreach($codes as $code) {
		$out[] = max(0, min(KEY_PREF_MAX_CODE, (int)$code));
	}
	return serialize(array_slice($out, 0, KEY_PREF_MAX_CODES));
}

/* the user's key codes for $name, or null when the pref is unset or broken.
 * a broken value is reported and treated as unset. */
function keyPrefGet($user, $name)
{
	$value = $user->getPref($name);
	$codes = keyPrefDecode($value);
	if($codes === null) {
		trigger_error("ignored an invalid $name preference for user ".$user->id(), E_USER_NOTICE);
		return null;
	}
	return count($codes) > 0 ? $codes : null;
}

?>
