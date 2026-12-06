extends Control

@onready var player: YouTubePlayer = %YouTubePlayer
@onready var status: Label = %Status

func _ready() -> void:
    player.player_created.connect(func():
        status.text = "Native WebView created. Loading demo video..."
        player.load_video("M7lc1UVf-VE")
    )
    player.player_error.connect(func(message: String):
        status.text = "Player error: " + message
    )
    %Play.pressed.connect(player.play)
    %Pause.pressed.connect(player.pause)
    %Seek.value_changed.connect(func(value: float): player.seek(value))
    %Volume.value_changed.connect(func(value: float): player.set_volume(roundi(value)))