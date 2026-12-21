<?php 	
	// Include, and check we've got a connection to the database.
	require_once( 'admin/mysqlConnectionInfo.inc' );
	if(!isset($link) || !$link) $link = openDbConnection();

	require_once( 'offensive/assets/functions.inc' );	
	require_once( 'offensive/assets/tabs.inc' );
	require_once( 'offensive/assets/core.inc' );
	require_once( 'offensive/assets/commentSearch.inc' );
	require_once( 'offensive/assets/searchForms.inc' );
	
	function start() {
		mustLogIn();
	}

	function head() {
		JS::add("/offensive/js/finduser.js");
		if(imageSearchEnabled()) {
			JS::add("/offensive/js/imagesearch.js");
		}
	}
	

	function searchPager($find, $sort, $page, $more) {
		$base = $_SERVER['SCRIPT_NAME']."?c=search&find=".urlencode($find)
		       .($sort == "relevance" ? "&sort=relevance" : "")."&p=";
		?>
		<table width="100%">
			<tr>
				<td width="200px">
					<?php if( $page > 0 ) { ?>
						<a href="<?= htmlEscape($base.($page - 1)) ?>">&laquo;&nbsp;<b>previous&nbsp;page</b></a>
					<?php } ?>
				</td>
				<td></td>
				<td style="text-align:right" width="200px">
					<?php if( $more ) { ?>
						<a href="<?= htmlEscape($base.($page + 1)) ?>"><b>next&nbsp;page</b></a>&nbsp;&raquo;
					<?php } ?>
				</td>
			</tr>
		</table>
		<?php
	}

	// a message in place of results, in a box of its own below the forms
	function searchMessage($html) {
		?>
<div class="contentbox">
	<div class="bluebox"><div class="entry"><?= $html ?></div></div>
</div>
		<?php
	}

	function doSearch( $find, $sort ) {
		$page = isset($_REQUEST['p']) && is_intger($_REQUEST['p']) ? max(0, (int)$_REQUEST['p']) : 0;
		$numperpage = 25;

		// deep pages are slow to reach, and nobody reads them
		if(($page + 1) * $numperpage > COMMENT_SEARCH_MAX_OFFSET) {
			searchMessage("Results stop after page ".intdiv(COMMENT_SEARCH_MAX_OFFSET, $numperpage).". Add a word to narrow the search.");
			return;
		}

		// ask for one extra to find out whether there is a next page
		try {
			$comments = core_searchcomments([
				"q" => $find,
				"sort" => $sort,
				"limit" => ($page * $numperpage).",".($numperpage + 1),
			]);
		} catch(PDOException $e) {
			trigger_error("comment search: ".$e->getMessage(), E_USER_WARNING);
			searchMessage('Search isn\'t working right now. Try again later.');
			return;
		} catch(Exception $e) {
			if($e->getCode() == 400) {
				searchMessage('Nothing to search for. Very common words like "the" are ignored, and a search needs at least one word that isn\'t excluded.');
			} else if($e->getCode() == 422 && $sort == "relevance") {
				searchMessage('That search matches too many comments to sort by best match. Add a less common word, or sort by newest.');
			} else if($e->getCode() == 422) {
				searchMessage('That search took too long. Add a less common word.');
			} else if($e->getCode() == 429) {
				searchMessage('You already have a search running. Try again in a moment.');
			} else {
				throw $e;
			}
			return;
		}
		$more = count($comments) > $numperpage;
		$comments = array_slice($comments, 0, $numperpage);

		if(count($comments) == 0) {
			?>
<div class="contentbox">
	<div class="bluebox"><div class="entry"><?= $page == 0 ? "No results." : "No more results." ?><?php
			if($page > 0) {
				searchPager($find, $sort, $page, false);
			}
			?></div></div>
</div>
			<?php
			return;
		}


		foreach($comments as $comment) {
			$upload = $comment->upload(); ?>
			<div class="contentbox">
				<div class="heading"><?php
				  // changeblog special header
					if($upload->id() == "211604") { ?>
						<a href="<?= Link::content("changeblog") ?>">changeblog</a>
						<br/><span class="blame">beat to fit. paint to match.</span><br/>
				<?php } else if( $upload->type() == 'topic' ) {
						$prefix = $upload->uploader()->status() == "admin" ? "" : "don't blame me,"; ?>
						<a href="<?= Link::thread($upload) ?>"><?= $upload->htmlFilename(); ?></a>
							<br/><span class="blame"><?= $prefix ?> <?= $upload->uploader()->htmlUsername() ?> started it.</span><br/>
				<?php } else { ?>
						<a href="<?= Link::upload($upload) ?>"><?= $upload->htmlFilename(); ?></a><br/><span class="blame">uploaded by <?= $upload->uploader()->htmlUsername() ?></span><br/>
				<?php } ?>
				</div>
			<?php
			// the comments page's markup (templates/comment.inc). it tallies
			// votes across a thread, which means nothing here, so each result
			// starts from zero.
			global $numgood, $numbad;
			$numgood = $numbad = 0;
			require("offensive/templates/comment.inc");
			?>
			</div>
			<?php
		}

		if($page > 0 || $more) {
			?>
<div class="contentbox">
	<div class="bluebox"><?php searchPager($find, $sort, $page, $more); ?></div>
</div>
			<?php
		}
	}

	function body() {
		$find = trim(array_key_exists("find", $_REQUEST) ? $_REQUEST['find'] : "");
		$sort = array_key_exists("sort", $_REQUEST) && $_REQUEST['sort'] == "relevance" ? "relevance" : "date_desc";
?>
<div class="contentbox">
	<div class="heading"><?php
		require("offensive/data/searchQuips.inc");
		echo htmlEscape($quip);
	?></div>
	<?php tabs(); ?>
	<?php searchFormsBox($find, $sort, $quips[$quip], strlen($find) > 0); ?>
</div>
<?php
		if( strlen( $find ) > 0 ) {
			doSearch( $find, $sort );
		}
	}
?>