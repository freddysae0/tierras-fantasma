extends GutTest
## S72: the clients of a multiplayer game wait for each other with files
## (dev/party_sync.gd), never with guessed pauses.

const PartySync := preload("res://dev/party_sync.gd")

var directory := ""
var a: RefCounted
var b: RefCounted


func before_each() -> void:
	directory = OS.get_user_data_dir().path_join("test_party_%d" % Time.get_ticks_usec())
	a = PartySync.new(directory, "A")
	b = PartySync.new(directory, "B")


func after_each() -> void:
	for file in DirAccess.get_files_at(directory):
		DirAccess.remove_absolute(directory.path_join(file))
	DirAccess.remove_absolute(directory)


func test_a_step_is_complete_when_everybody_has_arrived() -> void:
	assert_eq(a.missing("start", ["A", "B"]), ["A", "B"])
	a.post("start")
	assert_eq(b.missing("start", ["A", "B"]), ["B"])
	b.post("start")
	assert_eq(a.missing("start", ["A", "B"]), [])


func test_steps_do_not_mix() -> void:
	a.post("start")
	assert_eq(b.missing("start_2", ["A"]), ["A"])


func test_what_is_posted_arrives_as_it_was() -> void:
	var guid := (1 << 60) + 7  # a number of JSON would lose its last digits
	a.post("self", {"guid": guid, "name": "Íñigo", "level": 12})
	var got: Dictionary = b.read("self", "A")
	assert_eq(PartySync.guid_of(got), guid)
	assert_eq([got["name"], int(got["level"])], ["Íñigo", 12])


func test_what_has_not_been_posted_is_empty() -> void:
	assert_eq(b.read("self", "A"), {})


func test_nobody_waits_for_who_has_gone() -> void:
	a.post("gone")
	assert_eq(b.missing("start", ["A", "B"]), ["B"])
	assert_true(b.is_gone("A"))
	assert_false(b.is_gone("B"))


func test_a_half_written_file_is_not_read() -> void:
	var file := FileAccess.open(directory.path_join("self.A.json.tmp"), FileAccess.WRITE)
	file.store_string('{"name": "Al')
	file.close()
	assert_eq(b.missing("self", ["A"]), ["A"])
	assert_eq(b.read("self", "A"), {})


## On Windows a file can exist for an instant before it can be read: whoever
## waits for it must not take it for an empty answer.
func test_a_file_that_cannot_be_read_yet_has_not_arrived() -> void:
	FileAccess.open(directory.path_join("health.A.json"), FileAccess.WRITE).close()
	assert_eq(b.missing("health", ["A"]), ["A"])
	a.post("health")
	assert_eq(b.missing("health", ["A"]), [])
