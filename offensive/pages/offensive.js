function doOnloadStuff() {
	
}

function toggleVisibility( elem ) {
	if( ! elem ) return;
	elem.style.display = (elem.style.display == "") ? "none" : "";
}

function handleKeyDown( e ) {

	if( e == null && event != null ) {
		e = event;
	}

	if( e == null ) {
		return true;
	}
	
	var keycode = (e.which == null) ? e.keyCode : e.which;

	var id;
	
	switch( keycode ) {

		case 39:
			id = "previous";
		break;

		case 37:
			id = "next";
		break;

		case 38:
			id = "index";
		break;

		case 40:
			id = "comments";
		break;

		case 61:
		case 107:
			id = "good";
		break;

		case 109:
			id = "bad";
		break;

		case 80: // p
			id = "pickUp";
		break;

		
	}
	
	if( id && document.getElementById( id ) ) {
		document.location.href = document.getElementById( id ).href;
		return false;
	}

	return true;

}

