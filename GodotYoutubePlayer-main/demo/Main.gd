extends Control

var player: Object
var selected_video_id := ""
var audio_player: Object

@onready var player_host: Control = %PlayerHost
@onready var thumbnail_loader: YouTubeThumbnailLoader = %ThumbnailLoader
@onready var thumbnail: TextureRect = %Thumbnail
@onready var preview_area: Control = %PreviewArea
@onready var video_area: Control = %VideoArea
@onready var video_url: LineEdit = %VideoURL
@onready var status: Label = %Status
@onready var diagnostics_label: Label = %Diagnostics
@onready var audio_panel: ColorRect = %AudioModePanel
@onready var audio_url: LineEdit = %AudioURL
@onready var audio_title: LineEdit = %AudioTitle
@onready var audio_artist: LineEdit = %AudioArtist
@onready var audio_artwork: LineEdit = %AudioArtwork
@onready var audio_seek: HSlider = %AudioSeek
@onready var audio_status: Label = %AudioStatus


func _ready() -> void:
	thumbnail_loader.thumbnail_loaded.connect(_on_thumbnail_loaded)
	thumbnail_loader.thumbnail_failed.connect(_on_thumbnail_failed)

	%LoadPreview.pressed.connect(_load_preview)
	video_url.text_submitted.connect(func(_text: String): _load_preview())
	%PlayVideo.pressed.connect(_play_video)
	%BackToPreview.pressed.connect(_show_preview)
	%CheckNativeSupport.pressed.connect(_refresh_native_diagnostics)
	%AudioModeButton.pressed.connect(_open_audio_panel)
	%AudioClose.pressed.connect(_close_audio_panel)
	%AudioPlay.pressed.connect(_play_or_resume_audio)
	%AudioPause.pressed.connect(_pause_audio)
	%AudioStop.pressed.connect(_stop_audio)
	audio_seek.value_changed.connect(_seek_audio)
	%AudioVolume.value_changed.connect(_set_audio_volume)
	%Play.pressed.connect(_play_native_player)
	%Pause.pressed.connect(_pause_native_player)
	%Seek.value_changed.connect(_seek_native_player)
	%Volume.value_changed.connect(_set_native_volume)

	_create_native_player()
	_create_audio_player()
	audio_panel.hide()
	video_area.hide()
	%BackToPreview.hide()
	%Play.hide()
	%Pause.hide()
	%Seek.hide()
	%Volume.hide()
	%PlaybackInfo.hide()
	_refresh_native_diagnostics()
	_load_preview()


func _create_native_player() -> void:
	# Instantiate dynamically so this demo can still start when the GDExtension
	# library is missing or fails to load on the current mobile ABI.
	if not ClassDB.class_exists("YouTubePlayer"):
		player = null
		status.text = "YouTubePlayer GDExtension class is not registered on this device. Check the native library and Android custom build."
		return

	var instance: Object = ClassDB.instantiate("YouTubePlayer")
	if instance == null or not (instance is Control):
		player = null
		status.text = "The YouTubePlayer class exists, but Godot could not create its node instance."
		return

	player = instance
	var player_node := player as Control
	player_node.name = "YouTubePlayerRuntime"
	player_node.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	player_host.add_child(player_node)

	if player.has_signal("player_created"):
		player.connect("player_created", _on_player_created)
	if player.has_signal("player_error"):
		player.connect("player_error", _on_player_error)
	if player.has_signal("debug_message"):
		player.connect("debug_message", _on_player_debug_message)
	if player.has_signal("playback_ready"):
		player.connect("playback_ready", _on_playback_ready)
	if player.has_signal("playback_state_changed"):
		player.connect("playback_state_changed", _on_playback_state_changed)
	if player.has_signal("playback_progress"):
		player.connect("playback_progress", _on_playback_progress)
	if player.has_signal("playback_error"):
		player.connect("playback_error", _on_playback_error)


func _create_audio_player() -> void:
	if not ClassDB.class_exists("NativeAudioPlayer"):
		audio_status.text = "NativeAudioPlayer GDExtension class is unavailable. Install the updated Android library and Java service."
		return
	var instance: Object = ClassDB.instantiate("NativeAudioPlayer")
	if instance == null or not (instance is Node):
		audio_status.text = "Could not create NativeAudioPlayer."
		return
	audio_player = instance
	add_child(audio_player as Node)
	if audio_player.has_signal("playback_state_changed"):
		audio_player.connect("playback_state_changed", _on_audio_state_changed)
	if audio_player.has_signal("playback_progress"):
		audio_player.connect("playback_progress", _on_audio_progress)
	if audio_player.has_signal("playback_error"):
		audio_player.connect("playback_error", _on_audio_error)


func _open_audio_panel() -> void:
	preview_area.hide()
	video_area.hide()
	%PlayVideo.hide()
	%BackToPreview.hide()
	audio_panel.show()


func _close_audio_panel() -> void:
	audio_panel.hide()
	preview_area.show()
	%PlayVideo.show()
	%BackToPreview.hide()
	# Closing this panel intentionally does not stop the Android service.
	# Background audio may continue until the user pauses or stops it.


func _play_or_resume_audio() -> void:
	if not is_instance_valid(audio_player):
		audio_status.text = "Audio player is not available. Check the updated GDExtension and Android custom build."
		return
	if audio_player.call("get_playback_state") == 3:
		audio_player.call("resume")
		audio_status.text = "Resuming audio..."
		return
	var uri := audio_url.text.strip_edges()
	if uri.is_empty():
		audio_status.text = "Enter a direct audio file/stream URI or an authorized local media URI."
		return
	audio_player.call("request_notification_permission")
	var ok: bool = audio_player.call("play", uri, audio_title.text, audio_artist.text, audio_artwork.text)
	if ok:
		audio_status.text = "Starting native audio service..."
	else:
		audio_status.text = String(audio_player.call("get_last_error"))


func _pause_audio() -> void:
	if is_instance_valid(audio_player):
		audio_player.call("pause")


func _stop_audio() -> void:
	if is_instance_valid(audio_player):
		audio_player.call("stop")
		audio_status.text = "Audio stopped."
		audio_seek.set_value_no_signal(0.0)


func _seek_audio(value: float) -> void:
	if is_instance_valid(audio_player) and audio_seek.max_value > 0.0:
		audio_player.call("seek", value)


func _set_audio_volume(value: float) -> void:
	if is_instance_valid(audio_player):
		audio_player.call("set_volume", value)


func _on_audio_state_changed(state: int) -> void:
	match state:
		0:
			audio_status.text = "Audio stopped."
		1:
			audio_status.text = "Preparing audio source..."
		2:
			audio_status.text = "Playing audio in the Android media service. Background playback is enabled."
		3:
			audio_status.text = "Audio paused."
		4:
			audio_status.text = "Playback completed. Press Play / Resume to play it again."
		5:
			if is_instance_valid(audio_player):
				audio_status.text = String(audio_player.call("get_last_error"))


func _on_audio_progress(position: float, duration: float) -> void:
	if duration > 0.0:
		audio_seek.max_value = duration
		audio_seek.set_value_no_signal(minf(position, duration))


func _on_audio_error(message: String) -> void:
	audio_status.text = message


func _load_preview() -> void:
	thumbnail_loader.cancel()
	selected_video_id = YouTubeThumbnailLoader.extract_video_id(video_url.text)
	if selected_video_id.is_empty():
		status.text = "Enter a valid YouTube URL or video ID."
		thumbnail.texture = null
		%PlayVideo.disabled = true
		return

	thumbnail.texture = null
	%LoadPreview.disabled = true
	%PlayVideo.disabled = true
	status.text = "Loading video thumbnail..."
	thumbnail_loader.load_thumbnail(selected_video_id)


func _on_thumbnail_loaded(video_id: String, texture: Texture2D) -> void:
	if video_id != selected_video_id:
		return
	thumbnail.texture = texture
	%LoadPreview.disabled = false
	%PlayVideo.disabled = false
	status.text = "Thumbnail ready. Press Play Video to open the YouTube player."


func _on_thumbnail_failed(video_id: String, message: String) -> void:
	if not video_id.is_empty() and video_id != selected_video_id:
		return
	%LoadPreview.disabled = false
	%PlayVideo.disabled = true
	status.text = message


func _play_video() -> void:
	if selected_video_id.is_empty():
		_load_preview()
		return
	if not is_instance_valid(player):
		status.text = "Cannot play: the YouTubePlayer GDExtension is not loaded for this device."
		_refresh_native_diagnostics()
		return

	preview_area.hide()
	video_area.show()
	%PlayVideo.hide()
	%BackToPreview.show()
	%Play.show()
	%Pause.show()
	%Seek.show()
	%Volume.show()
	%PlaybackInfo.show()
	%PlaybackInfo.text = "Waiting for YouTube player..."
	%Seek.set_value_no_signal(0.0)
	%Seek.max_value = 0.0
	player.call("set_player_visible", true)
	player.call("load_video", selected_video_id)
	status.text = "Opening YouTube video..."


func _show_preview() -> void:
	if is_instance_valid(player):
		player.call("pause")
		player.call("set_player_visible", false)
	video_area.hide()
	preview_area.show()
	%BackToPreview.hide()
	%PlayVideo.show()
	%Play.hide()
	%Pause.hide()
	%Seek.hide()
	%Volume.hide()
	%PlaybackInfo.hide()
	status.text = "Thumbnail preview. Press Play Video to watch."


func _play_native_player() -> void:
	if is_instance_valid(player):
		player.call("play")


func _pause_native_player() -> void:
	if is_instance_valid(player):
		player.call("pause")


func _seek_native_player(value: float) -> void:
	if is_instance_valid(player):
		player.call("seek", value)


func _set_native_volume(value: float) -> void:
	if is_instance_valid(player):
		player.call("set_volume", roundi(value))


func _on_player_created() -> void:
	status.text = "Native WebView created. The YouTube embedded player is loading..."
	_refresh_native_diagnostics()


func _on_player_error(message: String) -> void:
	status.text = "Player error: " + message
	_refresh_native_diagnostics()


func _on_player_debug_message(message: String) -> void:
	status.text = "Native debug: " + message
	_refresh_native_diagnostics()


func _on_playback_ready(duration: float) -> void:
	%Seek.max_value = maxf(duration, 0.0)
	%PlaybackInfo.text = "Ready · %s" % _format_time(duration)
	status.text = "YouTube player is ready."
	_refresh_native_diagnostics()


func _on_playback_state_changed(state: int) -> void:
	var state_name := "Unknown"
	match state:
		-1: state_name = "Unstarted"
		0: state_name = "Ended"
		1: state_name = "Playing"
		2: state_name = "Paused"
		3: state_name = "Buffering"
		5: state_name = "Video cued"
	%PlaybackInfo.text = state_name
	if state == 0:
		status.text = "Video playback ended."
	elif state == 3:
		status.text = "Buffering video..."


func _on_playback_progress(current_time: float, duration: float) -> void:
	if duration > 0.0:
		%Seek.max_value = duration
	%Seek.set_value_no_signal(minf(current_time, %Seek.max_value))
	%PlaybackInfo.text = "%s / %s" % [_format_time(current_time), _format_time(duration)]


func _on_playback_error(code: int, message: String) -> void:
	status.text = "YouTube playback error %d: %s" % [code, message]
	%PlaybackInfo.text = "Playback error · %d" % code
	_refresh_native_diagnostics()


func _format_time(seconds: float) -> String:
	var safe_seconds := maxi(0, floori(seconds))
	return "%02d:%02d" % [int(safe_seconds / 60), safe_seconds % 60]


func _refresh_native_diagnostics() -> void:
	var lines: PackedStringArray = PackedStringArray()
	var extension_class_found := ClassDB.class_exists("YouTubePlayer")
	lines.append("GDExtension class registered: " + _check_text(extension_class_found))
	lines.append("NativeAudioPlayer class registered: " + _check_text(ClassDB.class_exists("NativeAudioPlayer")))
	if is_instance_valid(audio_player) and audio_player.has_method("get_diagnostics"):
		var audio_report: Dictionary = audio_player.call("get_diagnostics")
		lines.append("Native audio bridge available: " + _check_text(bool(audio_report.get("available", false))))
		var audio_error := String(audio_report.get("last_error", ""))
		if not audio_error.is_empty():
			lines.append("Audio detail: " + audio_error)

	if not is_instance_valid(player):
		lines.append("Native player instance: NOT CREATED")
		lines.append("Check that the addon .gdextension file and matching device-ABI .so are installed.")
		lines.append("Android also requires WebViewBridge.java in the custom Android build.")
		diagnostics_label.text = "\n".join(lines)
		return

	if not player.has_method("get_diagnostics"):
		lines.append("Native diagnostics API: NOT AVAILABLE (the installed .so may be outdated)")
		diagnostics_label.text = "\n".join(lines)
		return

	var report: Dictionary = player.call("get_diagnostics")
	lines.append("Native player instance: " + _check_text(bool(report.get("extension_instance", false))))
	lines.append("Platform: " + String(report.get("platform", "Unknown")))
	lines.append("Platform backend supported: " + _check_text(bool(report.get("platform_supported", false))))
	lines.append("Native preflight checks: " + _check_text(bool(report.get("available", false))))

	if String(report.get("platform", "")) == "Android":
		lines.append("AndroidRuntime: " + _check_text(bool(report.get("android_runtime_singleton", false))))
		lines.append("JavaClassWrapper: " + _check_text(bool(report.get("java_class_wrapper_singleton", false))))
		lines.append("WebViewBridge Java class: " + _check_text(bool(report.get("webview_bridge_class", false))))
		var bridge_error := String(report.get("webview_bridge_error", ""))
		if not bridge_error.is_empty():
			lines.append("Bridge detail: " + bridge_error)
	elif String(report.get("platform", "")) == "iOS":
		lines.append("WKWebView backend compiled: " + _check_text(bool(report.get("ios_webkit_backend_compiled", false))))

	lines.append("Native WebView created: " + _check_text(bool(report.get("webview_created", false))))
	lines.append("YouTube player ready: " + _check_text(bool(report.get("player_ready", false))))
	if bool(report.get("player_ready", false)):
		lines.append("Duration: " + _format_time(float(report.get("duration", 0.0))))
	diagnostics_label.text = "\n".join(lines)


func _check_text(value: bool) -> String:
	return "OK" if value else "NOT DETECTED"
