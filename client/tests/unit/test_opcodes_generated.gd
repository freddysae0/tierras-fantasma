extends GutTest
## The generated client/net/opcodes.gd matches shared/protocol/opcodes.json.


func test_generated_files_are_up_to_date() -> void:
	var root := ProjectSettings.globalize_path("res://").path_join("..").simplify_path()
	var output: Array = []
	# "py" first on Windows: there, "python" can be the Microsoft Store alias.
	var python := "py" if OS.get_name() == "Windows" and OS.execute("py", ["--version"]) == 0 else "python"
	var code := OS.execute(python, [root.path_join("tools/protocol/gen.py"), "--check"], output, true)
	if code == -1:
		pending("python is not available")
		return
	assert_eq(code, 0, "run python tools/protocol/gen.py\n%s" % "\n".join(output))
