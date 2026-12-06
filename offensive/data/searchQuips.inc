<?php

	// header phrases for the search page, each with the example search shown
	// in the comment search hint under it. a phrase without one (null) gets
	// an example picked at random, as do pages without a phrase.
	$quips = array(
		"hello. is it me you’re looking for?" => "i wonder where you are",
		"have you checked your butthole?" => "don’t say it yet",
		"if you’re lost you can look and you will find me" => "time after time",
		"two hands. flashlight. check." => "just clap your hands"
		);
	$quip = array_rand($quips);

?>
