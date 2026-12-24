<?php

	// seasonal flourishes. each occasion runs from its first day up to, not
	// including, its last, both "mm-dd" in the site's time zone. a range may
	// wrap the new year ("12-31" to "01-02"). while it runs, its name is a
	// class on every page's <html> and its files in offensive/occasions/
	// (<name>.css, <name>.js, either one optional) load after everything
	// else; no other day loads them. viewers who turn off the occasions pref
	// never get one. admins can preview one any day with ?occasion=<name>
	// (pageOccasions() in functions.inc).
	$occasions = array(
		"christmas" => array("12-23", "12-26"),
		"valentines" => array("02-14", "02-15"),
		"st-patricks" => array("03-17", "03-18")
	);

?>
