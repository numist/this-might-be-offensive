<?php
/* makes the large thumbnails (Upload::largeThumb()) that the hall of fame's
 * and the yearbook's thumbnail views would otherwise make a few at a time
 * while someone waits for the page: for the yearbook, the hall of fame's
 * top N of all time and each year's top YEAR_TOP. new uploads get theirs as
 * they're posted. uploads that already have one are skipped, so it is safe
 * to stop and run again. it pauses PAUSE seconds after each one it makes,
 * so the site keeps the CPU.
 *
 * usage: php admin/largeThumbBackfill.php /path/to/webroot [N]
 *
 * N is how deep to go into the all time list (default 1000). */

const PAUSE = 0.05;
const YEAR_TOP = 10;

if(php_sapi_name() != "cli") {
	echo "this script can only be run from the command line\n";
	exit(1);
}
if($argc < 2 || $argc > 3 || !is_dir($argv[1]) || ($argc == 3 && !ctype_digit($argv[2]))) {
	echo "usage: php ".$argv[0]." /path/to/webroot [N]\n";
	exit(1);
}
$hof = $argc == 3 ? (int)$argv[2] : 1000;

set_include_path(rtrim($argv[1], "/"));
// the Upload class comes with header.inc, which redirects anything that
// isn't https to it, and sets the time zone that the upload paths use
$_SERVER["HTTPS"] = "on";
$_SERVER["HTTP_HOST"] = "localhost";
$_SERVER["REQUEST_URI"] = "/";
require("offensive/assets/classes.inc");
$link = openDbConnection();

function query($sql) {
	global $link;
	if(!($result = mysqli_query($link, $sql))) {
		echo mysqli_error($link)."\n";
		exit(1);
	}
	return $result;
}

$counts = array("made" => 0, "had" => 0, "failed" => 0);

// makes the large thumbnails of the uploads $sql selects (up.* rows)
function fill($label, $sql) {
	global $counts;
	$result = query($sql);
	echo "$label: ".mysqli_num_rows($result)." uploads\n";
	while($row = mysqli_fetch_assoc($result)) {
		$upload = new Upload($row);
		if($upload->hasLargeThumb()) {
			$counts["had"]++;
			continue;
		}
		if($upload->largeThumb(true) == '') {
			// the file is missing or Imagick couldn't read it; it said why
			$counts["failed"]++;
		} else {
			$counts["made"]++;
			usleep((int)(PAUSE * 1000000));
		}
		$done = array_sum($counts);
		if($done % 100 == 0) {
			echo "  $done: ".json_encode($counts)."\n";
		}
	}
}

// the yearbook as core_getyearbook() lists it: each user's newest photo,
// if they've been seen in the last year or are in memoriam
fill("yearbook", "SELECT up.* FROM offensive_uploads up, users u
                  WHERE up.userid = u.userid AND up.type = 'avatar' AND up.status = 'normal'
                    AND up.id = (SELECT MAX(newest.id) FROM offensive_uploads newest
                                 WHERE newest.type = 'avatar' AND newest.userid = u.userid)
                    AND u.account_status != 'locked'
                    AND (u.timestamp > DATE_SUB(NOW(), INTERVAL 12 MONTH) OR u.account_status = 'memoriam')");

// the hall of fame of all time, in core_getuploads()' votes_desc order
fill("hall of fame, top $hof", "SELECT up.* FROM offensive_uploads up USE KEY (status_type_id), offensive_count_cache ca
                                WHERE ca.threadid = up.id AND up.type = 'image' AND up.status = 'normal'
                                ORDER BY ca.good DESC, ca.id DESC LIMIT $hof");

// each year's top YEAR_TOP, as the by year view ranks them (hofYearRanks())
fill("hall of fame, top ".YEAR_TOP." of each year",
     "SELECT * FROM (SELECT up.*, ROW_NUMBER() OVER (PARTITION BY YEAR(up.timestamp)
                                                     ORDER BY ca.good DESC, ca.id DESC) AS yearrank
                     FROM offensive_uploads up, offensive_count_cache ca
                     WHERE ca.threadid = up.id AND up.type = 'image' AND up.status = 'normal') ranked
      WHERE yearrank <= ".YEAR_TOP);

echo "done: ".json_encode($counts)."\n";
