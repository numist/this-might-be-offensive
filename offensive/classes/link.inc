<?php

class Link {
	static function setPref($key, $value) {
		require("offensive/data/preferences.inc");
		if(!in_array($key, $prefnames))
			trigger_error("$key is not a valid preference name!", E_USER_ERROR);
		
		return "/offensive/setPref.php?p=".$key."&v=".$value;
	}
	
	static function listFor($upload) {
		if(!is_object($upload)) {
			$upload = new Upload($upload);
		}
		
		switch($upload->type()) {
			case "topic":
				return Link::content("discussions");
			case "audio":
				return Link::content("audio");
			case "avatar":
				return Link::content("yearbook");
			default:
				trigger_error("unknown type ".$upload->type(), E_USER_WARNING);
				// intentional fall-through
			case "image":
				return Link::mainpage();
		}
	}
	
	static function mainpage() {
		return Link::content(me() ? me()->getPref("index") : "main");
	}
	
	// pagination links (search query_string)
	static function content($page) {
		assert('is_string($page)');
		return "/offensive/?c=".rawurlencode($page);
	}

	static function upload($upload) {
		if(!is_object($upload)) {
			$uploadid = $upload;
			$upload = new Upload($uploadid);

			if(!$upload->exists()) {
				trigger_error("\"$uploadid\" refers to nonexistent upload", E_USER_WARNING);
				return;
			}
		}

		if($upload->type() == "topic") {
			return Link::thread($upload);
		}
		
		return "/offensive/pages/pic.php?id=".$upload->id();
	}

	static function comment($comment) {
		if(!is_object($comment)) {
			$comment = new Comment($comment);
		}

		return Link::threadComment($comment->upload(), $comment->id());
	}

	// a comment in a thread, by id, for lists that have only the ids. the
	// comment param tells the server which comment the link is for (the
	// browser never sends the #), so a long thread can open on the comments
	// leading up to it (content/comments.inc). build every comment link
	// with this, or that falls back to the whole thread.
	static function threadComment($upload, $commentid) {
		return Link::thread($upload)."&comment=".(int)$commentid."#".(int)$commentid;
	}

	// a link to a comment on this site that only has the #id, the way
	// they were before threadComment(), given the comment param too.
	// $url is htmlEscape()d, as in a comment's text, and anything else
	// comes back unchanged.
	static function withCommentParam($url) {
		$host = preg_quote($_SERVER['HTTP_HOST'], "/");
		return preg_replace('/^(https?:\/\/'.$host.'\/offensive\/(?:index\.php)?\?(?=[^#]*\bc=comments\b)(?![^#]*[?;]comment=)[^#]*)#(\d+)/i',
		                    '$1&amp;comment=$2#$2', $url);
	}

	static function user($user) {
		if(!is_object($user)) {
			$user = new User($user);
		}

		return Link::content("user")."&userid=".$user->id();
	}

	static function thread($upload) {
		if(!is_object($upload)) {
			$upload = new Upload($upload);
		}
		return Link::content("comments")."&fileid=".$upload->id();
	}

	static function file($upload) {
		if(!is_object($upload)) {
			$upload = new Upload($upload);
		}
		assert('$upload->type() != "topic"');

		return $upload->URL();
	}

	static function rss($type) {
		assert('in_array($type, array("audio", "zip", "pic", "discuss"))');
        $token = new Token(" rss");

		return "/offensive/".$type."_rss.php?token=".$token->tokenid();
	}
}

?>