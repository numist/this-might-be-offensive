<?php

$prefnames = array(
	// indicates the user wants to hide content that is not safe for work
	"hide_nsfw",
	// indicates the user wants to hide content that might be offensive
	"hide_tmbo",
	// indicates the user wants to hid content that has been deemed by others as "bad"
	"hide_bad",
	
	// sorting for discussions
	"sortorder_discussions",
	// sorting for yearbook
	"sortorder_yearbook",
	// sorting for the images tab, "date_desc", "commented_desc" or "favorites_desc"
	"sortorder_images",
	
	// type of frontpage, "thumbs" or blank
	"index",
	
	// indicates if the user wants to view thumbnails in comments
	"thumbnails_in_comments",
	// indicates if the user wants link previews in comments to show on hover
	"hover_link_previews",
	// "0" if the user doesn't want seasonal flourishes (offensive/data/occasions.inc)
	"occasions",
	// indicates if the user wants the start of each comment in a profile's recent remarks
	"remark_previews",
	// indicates if the user wants each run of comments without text (votes only) collapsed to one row of totals
	"collapse_votes",
	// how many consecutive comments without text it takes for collapse_votes to collapse them
	"collapse_votes_min",
	// indicates if the user wants long threads collapsed to comment_window comments
	"collapse_threads",
	// how many earlier comments a link to one comment in a thread shows, and how many more "load more" adds (0 always shows the whole thread)
	"comment_window",
	// size of the thumbnails in thumbnail views, "large" or "small"
	"thumbnail_size",
	// indicates the user lets everyone see their favorites (?c=favorites).
	// only the settings page sets it, never setPref.php
	"favorites_public",
	
	// pickup id for images
	"ipickup",
	// and pickup id for topics
	"tpickup",
	// and pickup id for audio
	"apickup",
	// and pickup id for yearbook
	"ypickup",
	
	// key commands:
	// vote good
	"key_good",
	// vote bad
	"key_bad",
	// go to the next post in the stream
	"key_next",
	// go to the previous post in the stream
	"key_prev",
	// go to the index
	"key_index",
	// go to the comments for this upload
	"key_comments",
	// open the quick reply window
	"key_quick",
	// random image jump
	"key_random",
	// subscription toggle
	"key_subscribe",
	// favorite toggle
	"key_favorite",
	// image resize toggle
	"key_image_toggle"
);

$prefdefaults = array(
	"index" => "main",
	"sortorder_discussions" => "date_desc",
	"thumbnails_in_comments" => "1",
	"hover_link_previews" => "1",
	"occasions" => "1",
	"remark_previews" => "1",
	"collapse_votes" => "1",
	"collapse_votes_min" => "5",
	"collapse_threads" => "1",
	"comment_window" => "100",
	"thumbnail_size" => "large"
);

?>