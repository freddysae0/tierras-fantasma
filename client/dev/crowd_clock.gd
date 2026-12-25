extends Node
## Tells crowd_review.gd when every script has done its part of the frame.

signal reached


func _process(_delta: float) -> void:
	reached.emit()
