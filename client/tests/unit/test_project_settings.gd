extends GutTest
## S2: the world at the resolution of the screen, the interface in whole pixels
## (docs/arquitectura/cliente.md, "Decisiones").


func test_drawing_settings() -> void:
	assert_eq(ProjectSettings.get_setting("display/window/size/viewport_width"), 960)
	assert_eq(ProjectSettings.get_setting("display/window/size/viewport_height"), 540)
	assert_eq(ProjectSettings.get_setting("display/window/stretch/mode"), "canvas_items")
	assert_eq(ProjectSettings.get_setting("display/window/stretch/aspect"), "expand")
	assert_eq(ProjectSettings.get_setting("display/window/stretch/scale_mode"), "integer")
	assert_eq(ProjectSettings.get_setting("rendering/textures/canvas_textures/default_texture_filter"), 0, "nearest")
	assert_false(ProjectSettings.get_setting("rendering/2d/snap/snap_2d_transforms_to_pixel"), "the puppets move smoothly")
	assert_false(ProjectSettings.get_setting("rendering/2d/snap/snap_2d_vertices_to_pixel"))


func test_autoloads_in_order() -> void:
	assert_not_null(get_tree().root.get_node_or_null("Log"))
	assert_not_null(get_tree().root.get_node_or_null("Settings"))
	assert_not_null(get_tree().root.get_node_or_null("Game"))
