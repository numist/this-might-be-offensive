// settings page, keyboard navigation rows (offensive/content/settings.inc)
document.addEventListener("DOMContentLoaded", () => {
	const form = document.getElementById("keynav_form");
	if(!form) return;
	const rows = document.getElementById("keynav_rows");
	const template = document.getElementById("keynav_row");

	// the key box of the row being recorded, and its value before recording
	let recording = null;
	let oldKey = "";

	// change the keycode values into readable values
	for(const input of rows.querySelectorAll(".keycode")) {
		input.value = key_value(parseInt(input.value));
	}

	// put back the key of a row that got focus but no key press
	const clearRecording = () => {
		if(!recording) return;
		recording.value = oldKey;
		recording = null;
	};

	document.querySelector("#key_add button").addEventListener("click", () => {
		rows.append(template.content.cloneNode(true));
	});

	rows.addEventListener("click", (e) => {
		const del = e.target.closest(".key_delete");
		if(!del || rows.children.length < 2) return;
		const row = del.closest("#keynav_rows > div");
		if(recording && row.contains(recording)) recording = null;
		row.remove();
	});

	// focus on a key box starts recording a key
	rows.addEventListener("focusin", (e) => {
		if(!e.target.matches(".keycode")) return;
		clearRecording();
		recording = e.target;
		oldKey = recording.value;
		// empty, so the box shows its "press a key" placeholder
		recording.value = "";
	});

	rows.addEventListener("keydown", (e) => {
		if(e.target !== recording) return;
		let keycode = e.keyCode;

		e.preventDefault();

		// modifier keys
		if(keycode == 16 || keycode == 17 || keycode == 18 ||
		   keycode == 224 ||
		   keycode == 91 || keycode == 92 || keycode == 93) {
			return;
		}

		if(e.shiftKey) {
			keycode |= 256;
		}
		if(e.altKey) {
			keycode |= 512;
		}
		if(e.ctrlKey) {
			keycode |= 1024;
		}
		if(e.metaKey) {
			keycode |= 2048;
		}
		// TODO: remove key-agnosticism
		keycode |= 4096;

		const row = recording.closest("#keynav_rows > div");
		recording.value = key_value(keycode);
		recording = null;
		e.target.blur();
		row.querySelector(".registered_key").value = keycode;
	});

	// number the field names in row order before the form posts
	form.addEventListener("submit", () => {
		[...rows.children].forEach((row, i) => {
			row.querySelector("select").name = "key" + i;
			row.querySelector(".keycode").name = "ascii" + i;
			row.querySelector(".registered_key").name = "keycode" + i;
		});
	});
});

// keycode: [unshifted, shifted] characters. 59, 61 and 173 are Firefox's
// codes for ; = and -.
const PUNCTUATION_KEYS = {
	59: [";", ":"],
	61: ["=", "+"],
	173: ["-", "_"],
	186: [";", ":"],
	187: ["=", "+"],
	188: [",", "<"],
	189: ["-", "_"],
	190: [".", ">"],
	191: ["/", "?"],
	192: ["`", "~"],
	219: ["[", "{"],
	220: ["\\", "|"],
	221: ["]", "}"],
	222: ["'", "\""],
};

// return human readable key values
function key_value(keycode) {
  // meta keys
  let meta = "";
  if(keycode <= 255) {
    // TODO: remove key-agnosticism
    meta += "(agnostic) ";
  } else if(keycode & 256) {
    meta += "(shift) ";
  } else if(keycode & 512) {
    meta += "(alt) ";
  } else if(keycode & 1024) {
    meta += "(ctrl) ";
  } else if(keycode & 2048) {
    meta += "(meta) ";
  }
  keycode &= 255;
  
	// digits
	if(keycode >= 48 && keycode <= 57) {
		return meta+(keycode-48)+" (key)";
	}
	
	// numpad digits
	if(keycode >= 96 && keycode <= 105) {
		return meta+(keycode-96)+" (num)";
	}

	// punctuation, as on a US keyboard, which is what these keycodes assume.
	// a shifted key shows the character it types, so (shift) 191 is "?".
	if(keycode in PUNCTUATION_KEYS) {
		const [plain, shifted] = PUNCTUATION_KEYS[keycode];
		return meta === "(shift) " ? shifted : meta + plain;
	}

	if(keycode >= 65 && keycode <= 90) {
		return meta+String.fromCharCode(keycode).toLowerCase();
	}
	switch(keycode) {
		case 27:	return meta+"Esc";
		case 37:	return meta+"←";
		case 38:	return meta+"↑";
		case 39:	return meta+"→";
		case 40:	return meta+"↓";
		case 106: return meta+"* (num)";
		case 107: return meta+"+ (num)";
		case 109: return meta+"- (num)";
		case 110: return meta+". (num)";
		case 111: return meta+"/ (num)";
		case 112:	return meta+"F1";
		case 113:	return meta+"F2";
		case 114:	return meta+"F3";
		case 115:	return meta+"F4";
		case 116:	return meta+"F5";
		case 117:	return meta+"F6";
		case 118:	return meta+"F7";
		case 119:	return meta+"F8";
		case 120:	return meta+"F9";
		case 121:	return meta+"F10";
		case 122:	return meta+"F11";
		case 123:	return meta+"F12";

		default:	return meta+keycode;
	}
}
