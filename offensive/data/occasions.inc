<?php

	// seasonal flourishes. each occasion is a class that rootAttrs() puts on
	// every page's <html> from its first day up to, not including, its last,
	// both "mm-dd" in the site's time zone. a range may wrap the new year
	// ("12-31" to "01-02"). the class's look lives in styles/theme.css, so
	// adding the class by hand (devtools) previews it any day. viewers who
	// turn off the occasions pref never get one.
	$occasions = array(
		"christmas" => array("12-23", "12-26")
	);

?>
