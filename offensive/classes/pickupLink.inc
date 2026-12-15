<?php

class PickupLink {

	public static function content($c=null) {
		static $_content = null;
		
		if($c === null && $_content === null && array_key_exists("c", $_REQUEST)) {
			$_content = $_REQUEST["c"];
		} else if($c) {
			$_content = $c;
		}
		if($_content === null) {
			trigger_error("cannot determine content type", E_USER_ERROR);
		}
		
		return $_content;
	}
	
	private static function keys() {
		$ret = array();
		switch(PickupLink::content()) {
			case "yearbook":
			case "avatar":
				$ret["pref"] = "ypickup";
				$ret["cookie"] = me()->id()."lastavatar";
				break;
			case "audio":
				$ret["pref"] = "apickup";
				$ret["cookie"] = me()->id()."lasttrack";
				break;
			case "main":
			case "thumbs":
			case "image":
				$ret["pref"] = "ipickup";
				$ret["cookie"] = me()->id()."lastpic";
				break;
			case "discussions":
			case "topic":
				$ret["pref"] = "tpickup";
				$ret["cookie"] = me()->id()."lasttopic";
				break;
		}
		return $ret;
	}
	
	public static function get() {
		$ret = array();
	
		$keys = PickupLink::keys();
		if(count($keys) < 2) return $ret;
	
		// get db pickuplink
		if(me()->getPref($keys["pref"]) != null) {
			$ret["db"] = me()->getPref($keys["pref"]);
		}
		
		// get cookie pickuplink
		if(array_key_exists($keys["cookie"], $_COOKIE) && is_intger($_COOKIE[$keys["cookie"]])) {
			$ret["cookie"] = $_COOKIE[$keys["cookie"]];
		}
		
		return $ret;
	}
	
	// returns whether a (or both) pickuplink was updated
	public static function update($upload) {
		$ret = false;
		if(TMBO::readonly()) return false;
	
		if(!is_object($upload)) {
			$upload = new Upload($upload);
		}
		
		$keys = PickupLink::keys();
		if(count($keys) < 2) {
			return false;
		}

		// your own uploads move it only when you'd already read everything
		// before them. you open one from the upload page as soon as it's
		// posted, and moving past what you haven't seen yet would count it
		// as read. newCount() leaves your own out, so they aren't new either.
		$own = $upload->uploader()->id() == me()->id();

		// update the pickup cookie
		$cookie = array_key_exists($keys["cookie"], $_COOKIE) && is_intger($_COOKIE[$keys["cookie"]])
		          ? (int)$_COOKIE[$keys["cookie"]] : false;
		if($own ? $cookie !== false && $cookie < $upload->id() && PickupLink::caughtUp($cookie, $upload->id())
		        : $cookie === false || $cookie < $upload->id()) {
			setcookie($keys["cookie"], $upload->id(), time() + 3600*24*365*10, "/offensive/");
			$ret = true;
		}

		// update the pickup db entry
		$pref = me()->getPref($keys["pref"]) ? (int)me()->getPref($keys["pref"]) : false;
		if($own ? $pref !== false && $pref < $upload->id() && PickupLink::caughtUp($pref, $upload->id())
		        : $pref === false || $pref < $upload->id()) {
			me()->setPref($keys["pref"], $upload->id());
			$ret = true;
		}

		return $ret;
	}
	
	// whether everything between pickup link $from and upload $to is your
	// own or squelched, so nothing in between is new to you. one indexed
	// range scan (status_type_id) of at most 100 rows; more than that
	// counts as not caught up.
	private static function caughtUp($from, $to) {
		$sql = "SELECT userid FROM offensive_uploads
		        WHERE status = 'normal' AND type = '".sqlEscape(PickupLink::type())."'
		        AND id > ".(int)$from." AND id < ".(int)$to." AND userid != ".(int)me()->id()."
		        ORDER BY id LIMIT 100";
		$result = tmbo_query($sql);
		if(mysqli_num_rows($result) == 100) return false;
		while($row = mysqli_fetch_assoc($result)) {
			if(!me()->squelched($row["userid"])) return false;
		}
		return true;
	}

	// the upload type each content's pickup link steps through
	private static function type() {
		switch(PickupLink::content()) {
			case "yearbook":
			case "avatar":
				return "avatar";
			case "audio":
				return "audio";
			case "main":
			case "thumbs":
			case "image":
				return "image";
			case "discussions":
			case "topic":
				return "topic";
		}
		return false;
	}

	// where to pick up: the account's link, and this device's when it is
	// older. update() raises both, so the account's is never older than the
	// device's, and a device link in the same place adds nothing. returns
	// array("account" => id or false, "device" => id or false).
	private static function links() {
		$links = PickupLink::get();
		$account = array_key_exists("db", $links) ? (int)$links["db"] : false;
		$device = array_key_exists("cookie", $links) ? (int)$links["cookie"] : false;
		if($account === false) {
			$account = $device;
			$device = false;
		}
		if($device !== false && $device >= $account) {
			$device = false;
		}
		// the same count of new uploads means nothing you'd see is between
		// them: the device left off in the same place as the account
		if($device !== false && PickupLink::type() !== false
		   && is_int(PickupLink::newCount($device))
		   && PickupLink::newCount($device) === PickupLink::newCount($account)) {
			$device = false;
		}
		return array("account" => $account, "device" => $device);
	}

	// how many uploads there are after $id, as text: "7", or "100+" past a
	// hundred, the length of a page. leaves out squelched uploaders, like
	// the lists do, and your own uploads, which update() doesn't count as
	// seen. 0 if there are none. one indexed range scan
	// (status_type_id) of at most 101 rows.
	private static function newCount($id) {
		static $counts = array();
		if(array_key_exists($id, $counts)) return $counts[$id];

		$limit = 100;
		$sql = "SELECT userid FROM offensive_uploads
		        WHERE status = 'normal' AND type = '".sqlEscape(PickupLink::type())."' AND id > ".(int)$id."
		        ORDER BY id LIMIT ".($limit + 1);
		$result = tmbo_query($sql);
		$rows = mysqli_num_rows($result);
		$count = 0;
		while($row = mysqli_fetch_assoc($result)) {
			if($row["userid"] != me()->id() && !me()->squelched($row["userid"])) $count++;
		}
		$counts[$id] = $rows > $limit ? "$limit+" : $count;
		return $counts[$id];
	}

	// "pick up where you left off" above a list: a link to the last upload
	// the account saw, with how many are new since. when this device is
	// further behind, it reads "pick up where you left off:" with a link
	// "on this account" and one "on this device", each with its count,
	// which wrap together. when the account is caught up (read on another
	// device) but this device isn't, the account's reads "0 new", and the
	// p key follows the device's. when neither has anything new, it says so.
	// styles/grid.css draws it.
	public static function emit() {
		$links = PickupLink::links();
		if($links["account"] === false || PickupLink::type() === false) return;
		$count = PickupLink::newCount($links["account"]);
		$deviceCount = $links["device"] !== false ? PickupLink::newCount($links["device"]) : 0;
		if($count === 0 && $deviceCount === 0) {
?><div id="pickuplink">nothing new since you were here</div><?php
			return;
		}
		if($deviceCount === 0) {
?><div id="pickuplink"><span><a href="<?= Link::upload($links["account"]) ?>" id="pickUp">pick up where you left off</a> <?= $count ?> new</span></div><?php
			return;
		}
?><div id="pickuplink">pick up where you left off: <span><span><a href="<?= Link::upload($links["account"]) ?>"<?= $count !== 0 ? ' id="pickUp"' : "" ?>>on this account</a> <?= $count ?> new</span> <span><a href="<?= Link::upload($links["device"]) ?>"<?= $count === 0 ? ' id="pickUp"' : "" ?>>on this device</a> <?= $deviceCount ?> new</span></span></div><?php
	}

	// whether the list on this page marks the rows the pickup links point
	// at. only lists in upload order, newest first, should.
	private static $markRows = false;

	public static function markRows($mark = true) {
		PickupLink::$markRows = $mark;
	}

	// the attributes marking $upload's row in a list as where the account
	// (data-pickup) or this device (data-pickup-device) left off, holding
	// its label, and how many are new since (data-pickup-new). "" for any
	// other row, or when the list doesn't mark rows. styles/grid.css draws
	// them.
	public static function rowAttr($upload) {
		if(!PickupLink::$markRows || PickupLink::type() === false) return "";
		$links = PickupLink::links();
		$id = $upload->id();
		if($links["account"] !== false && $id == $links["account"]) {
			$count = PickupLink::newCount($id);
			return $count === 0 ? "" :
				' data-pickup="you were here."'
				.' data-pickup-new="'.htmlEscape("$count new since then").'"';
		}
		if($links["device"] !== false && $id == $links["device"]) {
			$count = PickupLink::newCount($id);
			return $count === 0 ? "" :
				' data-pickup-device="this device was here."'
				.' data-pickup-new="'.htmlEscape("$count new since then").'"';
		}
		return "";
	}
}
?>