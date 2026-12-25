class_name PuppetShadow
extends Node2D
## The shadow a puppet casts: its own pieces, all black, lying on the ground.
## It lives in the layer of shadows (WorldView), where those that cross do not
## get darker, and follows its owner from there.

var owner_node: Node2D:
	set(who):
		owner_node = who
		position = who.position
## Whose owner never moves (a tree): there is nothing to follow.
var still := false:
	set(on):
		still = on
		set_process(not on)
## Whether there is ground and body enough for a shadow.
var cast := true
var _mesh: ArrayMesh


func _init() -> void:
	material = ShaderMaterial.new()
	material.shader = PuppetPen.SHADER
	material.set_shader_parameter("is_shadow", true)
	material.set_shader_parameter("cast", Puppet.SHADOW_CAST)


func show_shape(pen: PuppetPen, reach: Rect2) -> void:
	pen.show_on(material)
	show_mesh(PuppetPen.mesh_for(pen.part_count()), reach)


## With a material that already has its pieces, shared with others (scenery).
func show_mesh(mesh: ArrayMesh, reach: Rect2) -> void:
	if mesh != _mesh:
		_mesh = mesh
		RenderingServer.canvas_item_set_custom_rect(get_canvas_item(), true, reach)
		queue_redraw()


func _process(_delta: float) -> void:
	if not is_instance_valid(owner_node):
		queue_free()
		return
	visible = cast and owner_node.is_visible_in_tree()
	position = owner_node.position


func _draw() -> void:
	if _mesh != null:
		draw_mesh(_mesh, null)
