<?php
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once( 'offensive/assets/functions.inc' );

	function start() {
		mustLogIn();

		if( array_key_exists("submit", $_REQUEST) && array_key_exists("topic", $_REQUEST) ) {
			$topic = trim( $_REQUEST['topic'] );
			if( strlen( $topic ) > 0 ) {
				$tid = createTopic($topic);
				
				id(new Upload($tid))->subscribe();
				
				if(array_key_exists("comment", $_REQUEST)) {
					core_postcomment(array("fileid" => $tid, "comment" => $_REQUEST['comment']));
				}
				
				header("Location: ".Link::thread($tid));
				exit;
			}
		}
	}
	
	function createTopic($topic) {
	
		global $link;
		$uid = me()->id();
		$sql = "INSERT INTO offensive_uploads ( userid, filename, ip, type )
					VALUES ( $uid, '".sqlEscape($topic)."', '" . sqlEscape($_SERVER['REMOTE_ADDR']) . "', 'topic' )";
		tmbo_query($sql);

	 	$threadid = mysqli_insert_id($link);
	
		$sql = "INSERT INTO offensive_count_cache(threadid, good, bad, tmbo, comments, repost) VALUES($threadid, 0, 0, 0, 0, 0)";
		tmbo_query($sql);
		
		$upload = new Upload($threadid);
		publishChange("topic", $upload->channels(), $upload->api_data(true));

		return $threadid;

	}
	
	require_once( 'offensive/assets/tabs.inc' );

	function body() {
?>
<div class="contentbox">
	<div class="heading">we need to talk.</div>

<?php
		global $activeTab;
		
		$activeTab = "discussions";

		tabs();
?>
		<div class="bluebox">
		
			<form id="newtopic_form" method="post" action="<?php echo $_SERVER['SCRIPT_NAME'] ?>">
				<input type="hidden" name="c" value="newtopic"/>
				<input type="text" name="topic" placeholder="subject" aria-label="subject"/>
				<textarea name="comment" rows="8" aria-label="first comment"></textarea>
				<input type="submit" name="submit" value="go"/>
			</form>
			
		</div>
	</div>
<?php
	}
?>
