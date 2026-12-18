extends Control

@onready var player: YouTubePlayer = %YouTubePlayer
@onready var thumbnail_loader: YouTubeThumbnailLoader = %ThumbnailLoader
@onready var thumbnail: TextureRect = %Thumbnail
@onready var preview_area: Control = %PreviewArea
@onready var video_area: Control = %VideoArea
@onready var video_url: LineEdit = %VideoURL
@onready var status: Label = %Status

var selected_video_id := ""


func _ready() -> void:
	player.player_created.connect(_on_player_created)
	player.player_error.connect(_on_player_error)
	thumbnail_loader.thumbnail_loaded.connect(_on_thumbnail_loaded)
	thumbnail_loader.thumbnail_failed.connect(_on_thumbnail_failed)

	%LoadPreview.pressed.connect(_load_preview)
	video_url.text_submitted.connect(func(_text: String): _load_preview())
	%PlayVideo.pressed.connect(_play_video)
	%BackToPreview.pressed.connect(_show_preview)
	%Play.pressed.connect(player.play)
	%Pause.pressed.connect(player.pause)
	%Seek.value_changed.connect(func(value: float): player.seek(value))
	%Volume.value_changed.connect(func(value: float): player.set_volume(roundi(value)))

	video_area.hide()
	%BackToPreview.hide()
	%Play.hide()
	%Pause.hide()
	%Seek.hide()
	%Volume.hide()
	_load_preview()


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

	preview_area.hide()
	video_area.show()
	%PlayVideo.hide()
	%BackToPreview.show()
	%Play.show()
	%Pause.show()
	%Seek.show()
	%Volume.show()
	player.set_player_visible(true)
	player.load_video(selected_video_id)
	status.text = "Opening YouTube video..."


func _show_preview() -> void:
	player.pause()
	player.set_player_visible(false)
	video_area.hide()
	preview_area.show()
	%BackToPreview.hide()
	%PlayVideo.show()
	%Play.hide()
	%Pause.hide()
	%Seek.hide()
	%Volume.hide()
	status.text = "Thumbnail preview. Press Play Video to watch."


func _on_player_created() -> void:
	status.text = "Native YouTube player ready. Choose a video and press Play Video."


func _on_player_error(message: String) -> void:
	status.text = "Player error: " + message
