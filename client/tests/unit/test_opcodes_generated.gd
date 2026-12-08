extends GutTest
## The generated client/net/opcodes.gd matches shared/protocol/opcodes.json.


func test_generated_files_are_up_to_date() -> void:
	var root := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var output: Array = []
	var code := OS.execute("python", [root.path_join("tools/protocol/gen.py"), "--check"], output, true)
	if code == -1:
		pending("python is not available")
		return
	assert_eq(code, 0, "run python tools/protocol/gen.py\n%s" % "\n".join(output))
