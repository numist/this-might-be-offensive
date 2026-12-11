<?php
/* copies comments from MariaDB into the PostgreSQL search index that comment
 * search reads (offensive/assets/commentSearch.inc, admin/database/search.sql).
 *
 * usage: php admin/commentSearchSync.php /path/to/webroot [--rebuild]
 *
 * without --rebuild it copies the comments added since the last run, which is
 * what cron does every minute. on an empty index, or one built with another
 * text search configuration than COMMENT_SEARCH_INDEX_CONFIG, it rebuilds.
 *
 * --rebuild builds a fresh index beside the live one and swaps it in at the
 * end, so search keeps working meanwhile. use it after changing how comments
 * are indexed (the text search configuration, say). a rebuild that is
 * stopped starts over the next time.
 *
 * comments are never deleted, so new ids are most of what there is to copy.
 * the rest are edits: each run also indexes again the comments edited since
 * the last one (offensive_comment_revisions), from their current text. only
 * the current text is searchable, not what an edit replaced.
 * only one copy runs at a time: a run that finds another one going exits. */

const BATCH = 10000;
// ids are assigned when a comment's INSERT starts but become visible when it
// commits, so one can show up behind a higher id the last run already read.
// re-reading the last few hundred comments each run picks those up.
const OVERLAP = 200;
const LOCK_KEY = 149; // pg_advisory_lock key, after the issue that started this
// an edit adds its row to offensive_comment_revisions just before it changes
// the comment, so a run can read the row before the new text is there.
// re-reading the last few edits each run picks those up.
const EDIT_OVERLAP = 100;

if(php_sapi_name() != "cli") {
	echo "this script can only be run from the command line\n";
	exit(1);
}
$rebuild = $argc == 3 && $argv[2] == "--rebuild";
if($argc < 2 || $argc > 3 || !is_dir($argv[1]) || ($argc == 3 && !$rebuild)) {
	echo "usage: php ".$argv[0]." /path/to/webroot [--rebuild]\n";
	exit(1);
}

set_include_path(rtrim($argv[1], "/"));
// not header.inc: it starts a session and redirects anything that isn't https.
require("admin/mysqlConnectionInfo.inc");
$link = openDbConnection();
require("offensive/assets/commentSearch.inc");

try {
	$pg = commentSearchDb();
} catch(PDOException $e) {
	fwrite(STDERR, "can't reach the comment search database: ".$e->getMessage()."\n");
	exit(1);
}
if(!$pg->query("SELECT pg_try_advisory_lock(".LOCK_KEY.")")->fetchColumn()) {
	if($rebuild) {
		echo "another sync is running; try again when it's done\n";
		exit(1);
	}
	exit(0);
}
$pg->exec(file_get_contents(get_include_path()."/admin/database/search.sql"));
$pg->exec("CREATE TEMPORARY TABLE staging (id integer, userid integer, body text)");

/* the id OVERLAP comments before $id, to start a run from */
function overlapStart($id)
{
	global $link;
	$result = mysqli_query($link, "SELECT id FROM offensive_comments WHERE id <= $id
	                               ORDER BY id DESC LIMIT 1 OFFSET ".OVERLAP);
	$row = $result ? mysqli_fetch_row($result) : null;
	return $row ? (int)$row[0] - 1 : 0;
}

/* copies comments with ids above $after into $table and returns the highest
 * id it read. with $state, keeps sync_state up to date as it goes. */
function copyComments($table, $after, $state, $progress = false)
{
	global $link, $pg;
	$copied = 0;
	$started = microtime(true);
	while(true) {
		$sql = "SELECT id, userid, comment FROM offensive_comments
		        WHERE id > $after AND comment <> '' ORDER BY id LIMIT ".BATCH;
		if(!($result = mysqli_query($link, $sql))) {
			fwrite(STDERR, mysqli_error($link)."\n");
			exit(1);
		}
		$rows = [];
		while($row = mysqli_fetch_row($result)) {
			// COPY text format: tab-separated, with backslash escapes
			$body = strtr(commentSearchText($row[2]), ["\\" => "\\\\", "\t" => "\\t", "\n" => "\\n", "\r" => "\\r"]);
			$rows[] = "$row[0]\t$row[1]\t$body";
			$after = (int)$row[0];
		}
		mysqli_free_result($result);
		if(count($rows) == 0) {
			return $after;
		}

		$pg->beginTransaction();
		$pg->pgsqlCopyFromArray("staging", $rows);
		// a comment that is only stopwords ("the") has nothing to find it by
		$pg->exec("INSERT INTO $table (id, userid, tsv)
		           SELECT id, userid, tsv FROM (
		               SELECT id, userid, to_tsvector('".COMMENT_SEARCH_INDEX_CONFIG."', body) AS tsv FROM staging
		           ) s WHERE length(tsv) > 0
		           ON CONFLICT (id) DO NOTHING");
		$pg->exec("TRUNCATE staging");
		if($state) {
			$pg->exec("UPDATE sync_state SET last_id = GREATEST(last_id, $after)");
		}
		$pg->commit();

		$copied += count($rows);
		if($progress) {
			fprintf(STDERR, "%d comments, up to id %d, %.0f/s\n", $copied, $after, $copied / (microtime(true) - $started));
		}
		if(count($rows) < BATCH) {
			return $after;
		}
	}
}

/* the highest offensive_comment_revisions id, 0 for none. null when the
 * table isn't there yet (admin/database/2026-12-11.sql). */
function lastRevisionId()
{
	global $link;
	$result = mysqli_query($link, "SELECT COALESCE(MAX(id), 0) FROM offensive_comment_revisions");
	if(!$result) {
		if(mysqli_errno($link) == 1146) {
			return null;
		}
		fwrite(STDERR, mysqli_error($link)."
");
		exit(1);
	}
	return (int)mysqli_fetch_row($result)[0];
}

/* indexes again, from their current text, the comments with edits after
 * revision id $after, and keeps sync_state.last_revision_id up to date. */
function copyEdits($after)
{
	global $link, $pg;
	$last = lastRevisionId();
	if($last === null || $last <= $after) {
		return;
	}
	$after = max(0, $after - EDIT_OVERLAP);
	while($after < $last) {
		$sql = "SELECT r.commentid, MAX(r.id) AS rid FROM offensive_comment_revisions r
		        WHERE r.id > $after AND r.id <= $last
		        GROUP BY r.commentid ORDER BY rid LIMIT ".BATCH;
		if(!($result = mysqli_query($link, $sql))) {
			fwrite(STDERR, mysqli_error($link)."
");
			exit(1);
		}
		$ids = [];
		$upto = $last;
		while($row = mysqli_fetch_row($result)) {
			$ids[] = (int)$row[0];
			$upto = (int)$row[1];
		}
		mysqli_free_result($result);
		if(count($ids) < BATCH) {
			$upto = $last;
		}
		if(count($ids) == 0) {
			break;
		}

		$result = mysqli_query($link, "SELECT id, userid, comment FROM offensive_comments
		                               WHERE id IN (".implode(",", $ids).") AND comment <> ''");
		if(!$result) {
			fwrite(STDERR, mysqli_error($link)."
");
			exit(1);
		}
		$rows = [];
		while($row = mysqli_fetch_row($result)) {
			$body = strtr(commentSearchText($row[2]), ["\\" => "\\\\", "\t" => "\\t", "\n" => "\\n", "\r" => "\\r"]);
			$rows[] = "$row[0]\t$row[1]\t$body";
		}
		mysqli_free_result($result);

		$pg->beginTransaction();
		// the new text may be all stopwords, and then there's nothing to find
		$pg->exec("DELETE FROM comments WHERE id IN (".implode(",", $ids).")");
		if(count($rows) > 0) {
			$pg->pgsqlCopyFromArray("staging", $rows);
			$pg->exec("INSERT INTO comments (id, userid, tsv)
			           SELECT id, userid, tsv FROM (
			               SELECT id, userid, to_tsvector('".COMMENT_SEARCH_INDEX_CONFIG."', body) AS tsv FROM staging
			           ) s WHERE length(tsv) > 0
			           ON CONFLICT (id) DO UPDATE SET userid = EXCLUDED.userid, tsv = EXCLUDED.tsv");
			$pg->exec("TRUNCATE staging");
		}
		$pg->exec("UPDATE sync_state SET last_revision_id = GREATEST(last_revision_id, $upto)");
		$pg->commit();
		$after = $upto;
	}
}

$state = $pg->query("SELECT last_id, indexed_with, last_revision_id FROM sync_state")->fetch(PDO::FETCH_ASSOC);
$last = (int)$state["last_id"];
// An index from before indexed_with existed was built with 'english'.
$built_with = $state["indexed_with"] !== null ? $state["indexed_with"] : ($last > 0 ? "english" : null);
if(!$rebuild && $last > 0 && $built_with === COMMENT_SEARCH_INDEX_CONFIG) {
	copyComments("comments", overlapStart($last), true);
	copyEdits((int)$state["last_revision_id"]);
	exit(0);
}

if(!$rebuild && $last > 0) {
	fwrite(STDERR, "the index was built with '$built_with', rebuilding with '".COMMENT_SEARCH_INDEX_CONFIG."'\n");
}

// a rebuild reads current text, so it covers the edits up to here. the ones
// made while it runs are picked up by the next run.
$revision_start = lastRevisionId();

// Load without the index and build it at the end, which is several times
// faster than keeping it up to date row by row.
$pg->exec("DROP TABLE IF EXISTS comments_new");
$pg->exec("CREATE TABLE comments_new (id integer PRIMARY KEY, userid integer NOT NULL, tsv tsvector NOT NULL)");
$pg->exec("ALTER TABLE comments_new ALTER tsv SET STATISTICS 10000"); // see search.sql
$last = copyComments("comments_new", 0, false, true);
fwrite(STDERR, "building the index\n");
$pg->exec("SET maintenance_work_mem = '256MB'");
$pg->exec("CREATE INDEX comments_new_tsv ON comments_new USING gin (tsv) WITH (fastupdate = off)");
// pick up what was posted during the build
$last = copyComments("comments_new", overlapStart($last), false);

$pg->beginTransaction();
$pg->exec("DROP TABLE comments");
$pg->exec("ALTER TABLE comments_new RENAME TO comments");
$pg->exec("ALTER INDEX comments_new_pkey RENAME TO comments_pkey");
$pg->exec("ALTER INDEX comments_new_tsv RENAME TO comments_tsv");
$pg->exec("UPDATE sync_state SET last_id = $last, indexed_with = '".COMMENT_SEARCH_INDEX_CONFIG."'".
          ($revision_start === null ? "" : ", last_revision_id = $revision_start"));
$pg->commit();
$pg->exec("ANALYZE comments");
fwrite(STDERR, "done, up to id $last\n");
