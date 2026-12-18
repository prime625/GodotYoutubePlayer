class_name YouTubeThumbnailLoader
extends Node

## Retrieves a public video's thumbnail metadata through the official YouTube
## Data API, then downloads the selected thumbnail image into memory.
## No thumbnail or API response is written to disk.

signal thumbnail_loaded(video_id: String, texture: Texture2D)
signal thumbnail_failed(video_id: String, message: String)

@export var youtube_data_api_key := ""

const VIDEO_API_URL := "https://youtube.googleapis.com/youtube/v3/videos"
const THUMBNAIL_SIZES := ["maxres", "standard", "high", "medium", "default"]

const REQUEST_STAGE_METADATA := 0
const REQUEST_STAGE_IMAGE := 1

var _request: HTTPRequest
var _video_id := ""
var _request_stage := REQUEST_STAGE_METADATA
var _request_generation := 0
var _image_url := ""


func _ready() -> void:
	_create_request(_request_generation)


func _create_request(generation: int) -> void:
	_request = HTTPRequest.new()
	_request.timeout = 20.0
	_request.max_redirects = 5
	_request.request_completed.connect(_on_request_completed.bind(generation))
	add_child(_request)


## Accepts an 11-character video ID or a standard YouTube video URL.
static func extract_video_id(input: String) -> String:
	var value := input.strip_edges()
	if value.is_empty():
		return ""

	var id_pattern := RegEx.new()
	id_pattern.compile("^[A-Za-z0-9_-]{11}$")
	if id_pattern.search(value) != null:
		return value

	# Standard watch URLs: youtube.com/watch?v=VIDEO_ID
	var watch_pattern := RegEx.new()
	watch_pattern.compile("[?&]v=([A-Za-z0-9_-]{11})(?:[&#]|$)")
	var watch_match := watch_pattern.search(value)
	if watch_match != null:
		return watch_match.get_string(1)

	# Short links, embeds, Shorts and YouTube live URLs.
	var path_pattern := RegEx.new()
	path_pattern.compile("(?:youtu\\.be/|youtube(?:-nocookie)?\\.com/(?:embed|shorts|live)/)([A-Za-z0-9_-]{11})")
	var path_match := path_pattern.search(value)
	if path_match != null:
		return path_match.get_string(1)

	return ""


## Starts an official videos.list lookup, then downloads the best thumbnail
## size returned by the API.
func load_thumbnail(input: String) -> void:
	var parsed_id := extract_video_id(input)
	_request_generation += 1
	if is_instance_valid(_request):
		_request.cancel_request()
		_request.queue_free()
	_create_request(_request_generation)

	_video_id = parsed_id
	_image_url = ""
	_request_stage = REQUEST_STAGE_METADATA

	if parsed_id.is_empty():
		thumbnail_failed.emit("", "Enter a valid YouTube video URL or 11-character video ID.")
		return

	if youtube_data_api_key.strip_edges().is_empty():
		thumbnail_failed.emit(parsed_id, "Set a YouTube Data API v3 key on the ThumbnailLoader node first.")
		return

	var url := VIDEO_API_URL + "?part=snippet&id=" + parsed_id + "&fields=items(snippet(thumbnails))&key=" + youtube_data_api_key.uri_encode()
	var error := _request.request(url)
	if error != OK:
		thumbnail_failed.emit(parsed_id, "Could not start the YouTube thumbnail metadata request. Error: %s" % error)


func cancel() -> void:
	_request_generation += 1
	if is_instance_valid(_request):
		_request.cancel_request()
		_request.queue_free()
	_request = null
	_video_id = ""
	_image_url = ""


func _on_request_completed(
	result: int,
	response_code: int,
	_headers: PackedStringArray,
	body: PackedByteArray,
	generation: int
) -> void:
	if generation != _request_generation or _video_id.is_empty():
		return

	if result != HTTPRequest.RESULT_SUCCESS or response_code < 200 or response_code >= 300:
		thumbnail_failed.emit(_video_id, _make_http_error_message(result, response_code, body))
		return

	if _request_stage == REQUEST_STAGE_METADATA:
		_handle_metadata_response(body)
	else:
		_handle_thumbnail_response(body)


func _handle_metadata_response(body: PackedByteArray) -> void:
	var response: Variant = JSON.parse_string(body.get_string_from_utf8())
	if typeof(response) != TYPE_DICTIONARY:
		thumbnail_failed.emit(_video_id, "YouTube returned an unreadable thumbnail response.")
		return

	if response.has("error"):
		var api_error: Dictionary = response.get("error", {})
		thumbnail_failed.emit(_video_id, String(api_error.get("message", "YouTube Data API request failed.")))
		return

	var items: Array = response.get("items", [])
	if items.is_empty():
		thumbnail_failed.emit(_video_id, "YouTube did not return a public video for this ID.")
		return

	var video: Dictionary = items[0]
	var snippet: Dictionary = video.get("snippet", {})
	var thumbnails: Dictionary = snippet.get("thumbnails", {})
	_image_url = _select_thumbnail_url(thumbnails)
	if _image_url.is_empty():
		thumbnail_failed.emit(_video_id, "YouTube did not provide a thumbnail for this video.")
		return

	_request_stage = REQUEST_STAGE_IMAGE
	var error := _request.request(_image_url)
	if error != OK:
		thumbnail_failed.emit(_video_id, "Could not start the thumbnail image download. Error: %s" % error)


func _select_thumbnail_url(thumbnails: Dictionary) -> String:
	for size in THUMBNAIL_SIZES:
		var thumbnail_info: Dictionary = thumbnails.get(size, {})
		var url := String(thumbnail_info.get("url", ""))
		if not url.is_empty():
			return url
	return ""


func _handle_thumbnail_response(body: PackedByteArray) -> void:
	var image := Image.new()
	var image_error := image.load_jpg_from_buffer(body)
	if image_error != OK:
		image_error = image.load_png_from_buffer(body)

	if image_error != OK or image.get_width() <= 0 or image.get_height() <= 0:
		thumbnail_failed.emit(_video_id, "YouTube returned an image that Godot could not decode.")
		return

	var texture := ImageTexture.create_from_image(image)
	thumbnail_loaded.emit(_video_id, texture)


func _make_http_error_message(result: int, response_code: int, body: PackedByteArray) -> String:
	var response_text := body.get_string_from_utf8()
	var parsed: Variant = JSON.parse_string(response_text)
	if typeof(parsed) == TYPE_DICTIONARY and parsed.has("error"):
		var api_error: Dictionary = parsed.get("error", {})
		return String(api_error.get("message", "YouTube request failed."))
	return "Thumbnail request failed (HTTP %s, result %s). Check the Internet permission and network connection." % [response_code, result]
