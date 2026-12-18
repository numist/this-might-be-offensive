<?php
	set_include_path("../..");
	require_once("offensive/assets/header.inc");
	require_once("offensive/assets/functions.inc");
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();
	require_once("offensive/assets/classes.inc");
	require_once("offensive/assets/core.inc");
	require_once("offensive/classes/assets.inc");
	require_once("offensive/assets/picContext.inc");

	mustLogIn();
	time_start($ptime);

	$id = "";
	if(array_key_exists("id", $_REQUEST)) {
		$id = $_REQUEST["id"];
	}

	if(!is_intger($id)) {
		header( "Location: /offensive/" );
		exit;
	}

	$upload = core_getupload($id);
	if(!$upload->exists()) {
		header( "Location: /offensive/" );
		exit;
	}
	PickupLink::content($upload->type());

	if(array_key_exists("random", $_REQUEST)) {
		header("Location: ".Link::upload(get_random_id($upload)));
		exit;
	}

	if($upload->type() == "topic") {
		header("Location: ".Link::thread($id));
		exit;
	}

	// the list being browsed, or null for the main feed
	$context = PicContext::fromRequest($upload);

	###########################################################################
	// update pickuplinks, which only the main feed and the yearbook move
	global $autoplay;

	$autoplay = !$context || $context->movesPickup() ? PickupLink::update($upload) : false;

	if(array_key_exists('loop', $_REQUEST)) {
		$autoplay = true;
	}

	###########################################################################
	function get_random_id($upload) {
		$pickuplinks = PickupLink::get();

		$filter = me()->getPref("hide_nsfw") ? " AND nsfw = 0" : "";
		$filter .= me()->getPref("hide_tmbo") ? " AND tmbo = 0" : "";
		$sql = "SELECT id FROM offensive_uploads WHERE type='".$upload->type()."' AND status='normal' AND id < ".(int)min($pickuplinks).$filter." ORDER BY RAND() LIMIT 1";
		$res = tmbo_query($sql);
		$row = mysqli_fetch_assoc( $res );
		return($row['id']);
	}

	// lets swipenav.js preload the neighboring image without fetching its page
	// (a page fetch would move the pickup link)
	function preload_attr($neighbor) {
		if(!$neighbor || $neighbor->filtered()) return "";
		if($neighbor->type() != "image" && $neighbor->type() != "avatar") return "";
		if($neighbor->URL() == "") return "";
		return 'data-image="'.htmlEscape($neighbor->URL()).'"';
	}

	function getFileSize( $fpath ) {
		$k = "";
		if( file_exists( $fpath ) ) {
			$size = filesize( $fpath );
			$k = byte_format($size);
		}
		return $k;
	}
	###########################################################################
?>
<!DOCTYPE HTML>

<html<?= me() && me()->getPref("hover_link_previews") == 0 ? ' data-hover-previews="off"' : "" ?>>
	<head>
		<meta http-equiv="Content-Type" content="text/html;charset=UTF-8">
		<?php include 'includes/meta.inc'; ?>
		<META NAME="ROBOTS" CONTENT="NOARCHIVE" />
		<title>[<?= $upload->type() ?>] : <?= htmlEscape($upload->filename()) ?> </title>
		<!-- <?php if($upload->next_filtered()) { ?>
			<link rel="prefetch" href="<?= $_SERVER['SCRIPT_NAME'] ?>?id=<?= $upload->next_filtered()->id() ?>"/>
		<?php } ?> -->

		<script type="text/javascript">
			// handle a keybased event. this code was incorporated from offensive.js, which has now been deprecated
			function handle_keypress(e)
			{
				// keycode translation
	      <?php require("offensive/data/keynav.inc");
	            require_once("offensive/assets/keyPrefs.inc"); ?>
	      function composite_keycode(e)
	      {
	        var keycode = (e.which == null) ? e.keyCode : e.which;
					if(e.shiftKey) {
	    		  keycode |= <?= KEY_SHIFT ?>;
	    		}
	    		if(e.altKey) {
	    		  keycode |= <?= KEY_ALT ?>;
	    		}
	    		if(e.ctrlKey) {
	    		  keycode |= <?= KEY_CTRL ?>;
	    		}
	    		if(e.metaKey) {
	    		  keycode |= <?= KEY_META ?>;
	    		}
	    		// TODO: remove key-agnosticism
	    		keycode |= <?= KEY_META_AWARE ?>;

	    		return keycode;
	      }

			  // potential actions
			  function nav_to_id(id) {
          if(document.getElementById(id)) {
  					document.location.href = document.getElementById(id).href;
  				}
        }
        
      	function key_next()     { nav_to_id("next"); };
      	function key_prev()     { nav_to_id("previous"); };
      	function key_comments() { nav_to_id("comments"); };
      	function key_index()    { nav_to_id("index"); };
        function key_good() { do_vote($("#good")); };
      	function key_bad()  { do_vote($("#bad")); };
      	function key_quick() { $("#qc_dialog").dialog("open"); };
      	function key_subscribe() { handle_subscribe($('.subscribe_toggle:visible'),e,$("#good").attr("name")); };
      	function key_favorite() { document.querySelector("#picMenu form.favorite")?.requestSubmit(); };
        function key_random() { document.location.href = "<?= Link::upload($upload) ?>&random"; };
        function key_image_toggle() { toggleImageSize(); };
      	
				if(e == null)  return true;
        var keycode = composite_keycode(e);

        <?php // get the user's keyboard navigation preferences
				$prefs = array();
				foreach($key_options as $option => $foo) {
					if($option == "noselect") continue;
					$codes = keyPrefGet(me(), $option);
					if($codes !== null) {
						$prefs[$option] = $codes;
					}
				}
				if(count($prefs) == 0) {
				  $prefs = $key_defaults;
			  }
        
        foreach($prefs as $action => $codes) {
          foreach($codes as $code) {
            // TODO: remove key-agnosticism
            if($code <= KEY_CODE_MASK) {
              // code is modifier-agnostic ?>
            if(<?= (int)$code ?> == (keycode & <?= KEY_CODE_MASK ?>)) {
            <?php } else {
              // code is modifier-strict ?>
            if(<?= (int)$code ?> == keycode) {
            <?php } ?>
              
              e.preventDefault();
              <?= $action ?>();
              return false;
            }
        
        <?php }
        }?>

				return true;
			}
		</script>
		<script type="text/javascript" src="/socket.io/socket.io.js"></script>
<?php
	CSS::add("/styles/theme.css");
	if(getenv('TMBO_ENV') === 'development') {
		CSS::add("/styles/theme.dev.css");
	}
	CSS::add("/styles/jquery-ui-1.8.17.custom.css");
	CSS::add("/styles/pic.css");
	CSS::emit();
	JS::add("/offensive/js/jquery-1.7.1.min.js");
	JS::add("/offensive/js/tmbolib.js");
	JS::add("/offensive/js/jquery-ui-1.8.17.custom.min.js");
	JS::add("/offensive/js/jquery.ba-outside-events.min.js");
	JS::add("/offensive/js/subscriptions.js");
	JS::add("/offensive/js/favorites.js");
	JS::add("/offensive/js/imagezoom.js");
	JS::add("/offensive/js/imagemap.js");
	JS::add("/offensive/js/picui.js");
	JS::add("/offensive/js/swipenav.js");
	JS::add("/offensive/js/drafts.js");
	JS::add("/offensive/js/analytics.js");
	JS::emit();
?>
		<script type="text/javascript">
			var me = {
				hide_nsfw: <?= me()->getPref("hide_nsfw") == 1 ? 'true' : 'false' ?>,
				hide_tmbo: <?= me()->getPref("hide_tmbo") == 1 ? 'true' : 'false' ?>,
				hide_bad: <?= me()->getPref("hide_bad") == 1 ? 'true' : 'false' ?>,
				squelched: <?= json_encode(me()->squelched_list()) ?>
			}
			getSocket("<?php $t = new Token("realtime"); echo $t->tokenid(); ?>", function(socket) {
				socket.on('comment', function(comment) {
					var stats_row = $("#voting_stats");
					if (comment.comment) {
						var comments_count = parseInt(stats_row.find('#count_comment').text()) + 1;
						stats_row.find('#count_comment').text(comments_count);
					}
					if (comment.vote) {
						var replace = comment.vote == 'this is good' ? '#count_good' : '#count_bad';
						var vote_count = parseInt(stats_row.find(replace).text()) + 1;
						stats_row.find(replace).text(vote_count);
					}
					if (comment.tmbo) {
						var tmbo_span = stats_row.find('#count_tmbo');
						if (tmbo_span.length == 0) {
							stats_row.find("#count_bad").after('<span id="count_tmbo" class="tmbos">0</span>');
							tmbo_span = stats_row.find('#count_tmbo');
						}
						var tmbo_count = parseInt(tmbo_span.text()) + 1;
						tmbo_span.text(tmbo_count);
					}
				});
				socket.emit('subscribe', '/uploads/<?= $upload->id() ?>');
			});

		</script>
	</head>
	<body id="pic">
		<?php oldBrowserNotice(); ?>
		<!-- message, or the list being browsed and a way back to the main feed -->
		<div id="pic_header"<?= $context ? " data-context" : "" ?>>
			<?php if(count($prefs) == 0) { ?>
				<div id="instruction_link"><a href="#">?</a></div>
			<?php } ?>
			<?php if($context) { ?>
				<div>browsing <?= $context->describe() ?>. <a href="<?= Link::upload($upload) ?>"><?= $context->backLabel() ?></a></div>
			<?php } else { ?>
				<div>consciousness doesn't really exist. it's just another one of our ideas.</div>
			<?php } ?>
		</div>
		<?php if(count($prefs) == 0) { ?>
			<div id="instructions">
				keyboard commands:<br />
				← = newer. ↑ = index. → = older. ↓ = comments . + or = votes [ this is good ]. - votes [ this is bad ] .<br />
				q = quick comment, Esc closes quick comment box, ? = random image.<br />
				( change 'em in your <a href="<?= Link::content("settings") ?>">settings</a>. )
			</div>
		<?php } ?>
		
		<!-- quick comment box -->
		<div id="qc_dialog" style="display: none;">
			<a name="form"></a>
			<form id="qc_form"<?php if(!$upload->canComment()) { ?> style="display: none;"<?php } ?>>
					<input type="hidden" value="329310" name="fileid" id="qc_fileid">
					<input type="hidden" name="c" value="comments">
					<textarea cols="64" rows="6" name="comment" id="qc_comment" data-draft="<?= me()->id() ?>:<?= $upload->id() ?>"></textarea>

					<?php if($upload->canVote()) { ?>
						<div id="qc_vote">
							<table><tbody><tr><td width="200px">
							<input class="qc_tigtib" id="qc_novote" type="radio" value="novote" name="vote" checked="">
							<br>
          	
							<input class="qc_tigtib" type="radio" name="vote" value="this is good" id="qc_tig">
							<label for="qc_tig">[ this is good ]</label><br>
          	
							<input class="qc_tigtib" type="radio" name="vote" value="this is bad" id="qc_tib">
							<label for="qc_tib">[ this is bad ]</label><br>
							</td>
							<td>
							<input type="checkbox" name="offensive" value="omg" id="qc_tmbo">
							<label for="qc_tmbo">[ this might be offensive ]</label><br>
          	
							<input type="checkbox" name="repost" value="police" id="qc_repost">
							<label for="qc_repost">[ this is a repost ]</label><br>
							<input type="checkbox" name="subscribe" value="subscribe" id="qc_subscribe">
							<label for="qc_subscribe">[ subscribe ]</label><br>
							</td></tr></tbody></table>
          	
						</div>
					<?php } ?>
					<div id="qc_go" style="text-align: center">
						<input type="submit" name="submit" value="go">
					</div>
			</form>
			<div id="qc_comments">
			  <div id="qc_commentrows">
			  </div>
			</div>
		</div>

		<?php
		// the image's own size, for pic.css: it keeps a tall image from
		// shrinking to a sliver, and sizes the map of the image (#imageMap).
		// an image more than 2.5 times taller than wide (a long comic, a page
		// capture) or wider than tall (a panorama) can't usefully fit the
		// screen, so pic.css fits its short side and lets the long side scroll
		$imageSize = "";
		$imageShape = "";
		if(($upload->type() == "image" || $upload->type() == "avatar") && !$upload->filtered() && $upload->file() != "") {
			$dimensions = $upload->dimensions();
			if(is_int($dimensions[0]) && is_int($dimensions[1]) && $dimensions[0] > 0 && $dimensions[1] > 0) {
				$imageSize = ' style="--image-width: '.$dimensions[0].'px; --image-ratio: '.round($dimensions[1] / $dimensions[0], 4).';"';
				if(2 * $dimensions[1] > 5 * $dimensions[0]) {
					$imageShape = ' data-shape="tall"';
				} else if(2 * $dimensions[0] > 5 * $dimensions[1]) {
					$imageShape = ' data-shape="wide"';
				}
			}
		} ?>
		<div id="content"<?= $imageSize ?>>
			<div id="heading" style="white-space:nowrap;">
				<?php if($imageSize) { ?>
					<div id="imageMap" aria-hidden="true"><div></div><div></div></div>
				<?php } ?>
				<span id="navigation_controls">
				<?php
				/*
				* navigation buttons, prev index next are dependant on type
				*/
				$index="";
				switch($upload->type()) {
					case "avatar":
						$index = "yearbook";
						break;
					case "audio":
						$index = "audio";
						break;
					default:
						$index = me()->getPref("index");
						break;
				}

				$indexLink = Link::content($index);

				// "next" is the one before this in the list (newer, in the
				// main feed), "previous" the one after it
				if($context) {
					$next = $context->before();
					$previous = $context->after();
					list($nextLabel, $previousLabel) = $context->labels();
					$indexLink = $context->listLink();
				} else {
					$next = $upload->next_filtered();
					$previous = $upload->prev_filtered();
					list($nextLabel, $previousLabel) = array("newer", "older");
				}

				if($next) {
					$style = ($next->is_nsfw() || $next->is_tmbo() ? 'class="warning_link"' : "") ?>
					<a id="next" <?= $style ?> <?= preload_attr($next) ?> href="<?= $context ? $context->link($next) : Link::upload($next) ?>" title="<?= htmlEscape($next->filename()) ?>"><?= $nextLabel ?></a>
				<?php } else { ?>
					<a href="<?= $indexLink ?>" id="next" style="visibility:hidden"><?= $nextLabel ?></a>
				<?php } ?>
				<span><a id="index" href="<?= $indexLink ?>">index</a></span>
				<?php if($previous) {
					$style = ($previous->is_nsfw() || $previous->is_tmbo() ? 'class="warning_link"' : "") ?>
					<a id="previous" <?= $style ?> <?= preload_attr($previous) ?> href="<?= $context ? $context->link($previous) : Link::upload($previous) ?>" title="<?= htmlEscape($previous->filename()) ?>"><?= $previousLabel ?></a>
				<?php } else { ?>
					<a id="previous" href="<?= $indexLink ?>" style="visibility:hidden"><?= $previousLabel ?></a>
				<?php } ?>
				</span>

				<!--
					comment block
				-->
				<span id="voting_stats">
					<a id="comments"
					href="<?= $context ? $context->threadLink($upload) : Link::thread($upload) ?>"><span
					id="count_comment" class="comments"><?= $upload->comments() ?></span><span
					class="commentlabel">comments</span><span
					id="count_good" class="goods"><?= $upload->goods() ?></span><span
					id="count_bad" class="bads"><?= $upload->bads() ?></span><?php
					if($upload->tmbos() > 0) { ?><span
						id="count_tmbo" class="tmbos"><?= $upload->tmbos() ?></span><?php
					} ?></a>
					<span id="quicklink">&nbsp;(<a id="quickcomment" href="#">quick</a>)</span>
				</span>

				<!--
					voting block
				-->
				<span id="voting_controls">
					<?php
					if($upload->canVote()) {
						// TODO: clean up
						$good_href = "href=\"/offensive/?c=comments&submit=submit&fileid=$id&vote=this%20is%20good&redirect=true\"";
						$bad_href = "href=\"/offensive/?c=comments&submit=submit&fileid=$id&vote=this%20is%20bad&redirect=true\"";
						$class = "on";
					} else {
						$good_href = $bad_href = "";
						$class = "off";
					}

					?>
					<span id="votelinks" class="<?= $class ?>">
						<span>vote:</span> <a name="<?= $upload->id() ?>" id="good" class="votelink" <?= $good_href ?>>[ this is good ]</a>
						<a name="<?= $upload->id() ?>" id="bad" class="votelink" <?= $bad_href ?>>[ this is bad ]</a>
					</span>
				</span>

				<!--
					on phones the rest of the bar collapses into this menu; on
					desktop the menu is laid out inline, and its copy of quick is
					hidden.
				-->
				<button id="picMenuButton" popovertarget="picMenu" popovertargetaction="toggle">more</button>
				<div id="picMenu" popover>
				<a href="#qc_dialog">quick comment</a>

				<!--
					subscribe block
				-->
				<span id="subscribe">
					<?php
					if($upload->subscribed()) { ?>
						<a class="subscribe_toggle" id="unsubscribeLink" href="/offensive/subscribe.php?un=1&fileid=<?= $id ?>" title="take this file off my 'unread comments' watch list.">unsubscribe</a>
					<?php 	} else { ?>
						<a class="subscribe_toggle" id="subscribeLink" href="/offensive/subscribe.php?fileid=<?= $id ?>" title="watch this thread for new comments.">subscribe</a>
					<?php 	} ?>
				</span>

				<!--
					favorite block
				-->
				<?= favoriteToggle($upload) ?>

				<!--
					filter block
				-->
				<span id="filter_controls">
					<span>filters:</span>
					<span style="margin-left:5px;"><?php
							if(me()->getPref("hide_nsfw") == 1) { ?>
									<a href="<?= Link::setPref("hide_nsfw", "") ?>" data-checked>nsfw<span>(on)</span></a>
							<?php } else { ?>
									<a href="<?= Link::setPref("hide_nsfw", 1) ?>">nsfw<span>(off)</span></a>
							<?php } ?>
					</span>
			
					<span style="margin-left:5px;"><?php
							if(me()->getPref("hide_tmbo") == 1) { ?>
											<a href="<?= Link::setPref("hide_tmbo", "") ?>" data-checked>tmbo<span>(on)</span></a>
							<?php } else { ?>
											<a href="<?= Link::setPref("hide_tmbo", 1) ?>">tmbo<span>(off)</span></a>
							<?php } ?>
					</span>
				</span>
				</div>
			</div>

			<!--
				filename/size block
			-->
			<?php if($upload->is_nsfw() || $upload->is_tmbo()) { ?>
			  <span class="warning_tags">
			  <?php
			  	if($upload->is_nsfw()) { ?>
			  		<a href="<?= Link::setPref("hide_nsfw", (me()->getPref("hide_nsfw") == 1 ? "" : "1")) ?>" title="<?= me()->getPref("hide_nsfw") == 1 ? "show" : "hide" ?> images that are not safe for work">[nsfw]</a><?php
			  	}
			  	if($upload->is_tmbo()) { ?>
			  		<a href="<?= Link::setPref("hide_tmbo", (me()->getPref("hide_tmbo") == 1 ? "" : "1")) ?>" title="<?= me()->getPref("hide_tmbo") == 1 ? "show" : "hide" ?> images that might be offensive">[tmbo]</a><?php
			  	}
			  	?>
			  </span>
			<?php }

				echo "<a href=\"".$upload->URL()."\" target=\"_blank\">" . htmlEscape($upload->filename()) . "</a>";

			?>
			<span id="dimensions" class="info"><?php
				if($upload->file() != "")
					echo getFileSize($upload->file());
			?></span>
			<br/>

			<!--
				username/time block
			-->
			<span id="upload_info" class="info">
				uploaded by <?= $upload->uploader()->htmlUsername() ?> @ <?= $upload->timestamp() ?>
			</span>
			<br/><br/>
			
			<!--
				file block
			-->
			<?php 

			if($upload->type() == "audio") {
				require_once("offensive/assets/id3.inc");
				
				if(file_exists($upload->file())) {
					$fp = fopen($upload->file(), 'r');
					$id3 = new getid3_id3v2($fp, $info);
					?><table><tr><td height="100px" width="100px" align="right"><?php
					if(array_key_exists('id3v2', $info) && array_key_exists('comments', $info['id3v2'])) {
						if(file_exists($upload->thumb())) {
							?>
							<a href="/offensive/ui/albumArt.php?id=<?= $upload->id() ?>"
								<?php if($upload->filtered()) { ?>
									onMouseOver='changesrc("th<?= $upload->id()?>","<?= $upload->thumbURL() ?>")'
							 		onMouseOut='changesrc("th<?= $upload->id() ?>","/offensive/graphics/th-filtered.gif")'
								<?php } ?> target="_blank"
							><img name="th<?= $upload->id()?>"
								src="<?= $upload->filtered()
									? "/offensive/graphics/th-filtered.gif" 
									: $upload->thumbURL() ?>"
								alt="album art" border="0"
							/></a>
							<?php
						}

						?></td><td><?php

						$tags = $info['id3v2']['comments'];

						if(array_key_exists('title', $tags)) { ?>
						<span style="color:var(--text-secondary)">Title: <?= htmlEscape(trim($tags['title'][0])); ?>
							<?php
							if(array_key_exists('tracknum', $tags)) {
								echo "(track ".(int)trim($tags['tracknum'][0]);
								if(array_key_exists('totaltracks', $tags)) {
									echo " of ".(int)trim($tags['totaltracks'][0]);
								}
								echo ")";
							}
							?>
						</span><br />
						<?php }

						if(array_key_exists('artist', $tags)) { ?>
							<span style="color:var(--text-secondary)">By: <?= htmlEscape(trim($tags['artist'][0])); ?></span><br />
						<?php }

						if(array_key_exists('album', $tags)) { ?>
							<span style="color:var(--text-secondary)">Album: <?= htmlEscape(trim($tags['album'][0])); ?></span><br /><br />
						<?php }
					}
					?></td></tr></table><?php

					?>

					<audio src="<?= $upload->URL() ?>" controls preload="metadata"<?php
						// only autoplay new uploads (or loops), and never one the viewer filters out
						if($autoplay && !$upload->filtered()) {
							echo " autoplay";
						}
						if(array_key_exists('loop', $_REQUEST)) {
							echo " loop";
						}
					?>><a href="<?= $upload->URL() ?>">download</a></audio>

					<?php if(!array_key_exists('loop', $_REQUEST)) { ?>
						<div style="text-align:right; max-width:500px">
							<a style="color:var(--bg-admin); text-decoration:underline" href="<?= $context ? $context->link($upload) : Link::upload($upload) ?>&loop">loop</a>
						</div>
					<?php } ?>
					<?php
				} else { ?>
					<div style="padding:128px;">[ got nothin' for ya ]</div><?php
				}
			} else if($upload->type() == "image" || $upload->type() == "avatar") {
				if( $upload->filtered() ) {
					?><div style="padding:128px;">[ <a id="imageLink" href="<?= $upload->URL() ?>" target="_blank">filtered</a>:<?php
						if($upload->squelched()) {
							echo " squelched <!-- ".$upload->uploader()->id()
							     ." - ".$upload->uploader()->username()." -->";
						}
						if($upload->filtered_nsfw()) {
							echo " nsfw";
						}
						if($upload->filtered_tmbo()) {
							echo " tmbo";
						}
						if($upload->filtered_bad()) {
							echo " bad";
						}
					?> ]</div><?php
				} else { ?>
					<div class="<?php echo $upload->is_nsfw() == 1 ? 'nsfw' : 'image' ?> u<?= $upload->uploader()->id() ?>">
						<?php if($upload->file() != "") { ?>
							<a id="imageLink" href="<?= $upload->URL() ?>"><img src="<?= $upload->URL() ?>" style="border:none;" id="image"<?= $imageShape ?>
								 max-width="<?= $dimensions[0] ?>px" max-height="<?= $dimensions[1] ?>px"/></a>
						<?php } else { ?>
							<div style="padding:128px;">[ got nothin' for ya ]</div>
						<?php } ?>
					</div>
					<?php
				} 
			} ?>
		</div>
    	
		<?php
		if(me()->status() == "admin") {
			?>
			<!--
			page stats block
			-->
			<br />
		
			<center><div class="ghost"><?= number_format(time_end($ptime), 3)."s php, ".number_format($querytime, 3)."s sql, ".count($queries)." queries\n\n <!--\n\n";
				var_dump($queries);
				echo "\n\n-->\n\n"; ?></div>
			<?php
			$loadavg = "/proc/loadavg";
			if(file_exists($loadavg) && is_readable($loadavg)) {
				$load = file_get_contents($loadavg);
				?>
				<div class="ghost"><?= $load ?></div>
				<?php
			}
?>			</center>
			<?php
		}
		?>
	</body>
</html>
