"""The illustrated home no longer expands uploaded PT35/I4 portraits."""
from pathlib import Path

source = (Path(__file__).resolve().parents[1] / "main/apps/home/app_home.cc").read_text()
stop = source[source.index("void home_stop()") :]
assert "home_profile_read_avatar" not in source
assert "apply_avatar" not in source
assert "LV_COLOR_FORMAT_I4" not in source
assert "LV_COLOR_FORMAT_RGB565A8" in source
assert "character_release" in stop
assert "lv_obj_delete(s_screen)" in stop
assert "home_portrait_index" not in source
print("Home portrait path: uploaded avatar stays off the illustrated home, frame buffer released in stop: PASS")
