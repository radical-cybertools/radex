"""The process-wide gate for Dragon calls, as `radex/dragon.hpp` states it.

Dragon calls in a process go in one at a time, in the order they arrive
(`RADEX_DRAGON_CALLS` changes how many). A call that has run for 10 ms
(`RADEX_DRAGON_CALL_AGE`, in milliseconds) stops counting, so a call that
waits holds the others back for that long at most.

The settings are read once per process, so each test runs its calls in a
Dragon process of its own, with its own environment.
"""

import json
import os
import sys
import textwrap

from dragon.native.process import Popen

# A call that waits for a key nobody writes, until its client's timeout, and
# a call on another client made while it waits.
_CHILD = textwrap.dedent("""\
    import json
    import sys
    import threading
    import time
    import traceback

    from radex.clients.core import DragonClient

    descriptor, out = sys.argv[1], sys.argv[2]
    result = {}


    def wait(waiter):
        start = time.monotonic()
        try:
            waiter.wait_for_picklable("nobody-writes-this", 4.0)
        except Exception as exc:
            result["waiter"] = type(exc).__name__
        result["waiter_s"] = time.monotonic() - start


    try:
        waiter = DragonClient(descriptor, 4)
        other = DragonClient(descriptor, 30)
        thread = threading.Thread(target=wait, args=(waiter,))
        thread.start()
        time.sleep(0.3)  # the waiting call is in
        start = time.monotonic()
        other.put_picklable("other", b"value")
        result["other_s"] = time.monotonic() - start
        thread.join()
    except Exception as exc:
        result["error"] = f"{type(exc).__name__}: {exc}"
        result["traceback"] = traceback.format_exc()
    with open(out, "w") as f:
        json.dump(result, f)
    """)


def _in_a_process(ddict, tmp_path, **env):
    """Run `_CHILD` in a Dragon process with `env` added; return its result."""
    script = tmp_path / "child.py"
    script.write_text(_CHILD)
    out = tmp_path / "result.json"
    proc = Popen(
        executable=sys.executable,
        args=[os.fspath(script), ddict.serialize(), os.fspath(out)],
        env={**os.environ, **env},
    )
    proc.wait(timeout=120)
    assert proc.returncode == 0
    return json.loads(out.read_text())


def _calls(ddict, tmp_path, **env):
    """The result of calls that must not fail."""
    result = _in_a_process(ddict, tmp_path, **env)
    assert "error" not in result, result.get("traceback")
    return result


def test_a_waiting_call_holds_the_next_call_back_for_the_age(ddict, tmp_path):
    result = _calls(ddict, tmp_path, RADEX_DRAGON_CALL_AGE="1500")
    assert result["waiter"] == "TimeoutError"
    # In at 0.3 s, out once the waiting call is 1.5 s old: well before the
    # waiting call's 4 s timeout.
    assert 0.9 < result["other_s"] < 3.0


def test_by_default_a_waiting_call_holds_the_next_call_back_briefly(ddict, tmp_path):
    result = _calls(ddict, tmp_path)
    assert result["waiter"] == "TimeoutError"
    assert result["other_s"] < 0.5


def test_two_calls_go_in_at_once_with_two_places(ddict, tmp_path):
    result = _calls(
        ddict, tmp_path, RADEX_DRAGON_CALLS="2", RADEX_DRAGON_CALL_AGE="3000"
    )
    assert result["other_s"] < 0.5


def test_a_bad_setting_fails_the_client(ddict, tmp_path):
    for env in (
        {"RADEX_DRAGON_CALLS": "two"},
        {"RADEX_DRAGON_CALL_AGE": "-5"},
        {"RADEX_DRAGON_CALL_AGE": "0"},
    ):
        result = _in_a_process(ddict, tmp_path, **env)
        (name,) = env
        assert result["error"].startswith("ValueError"), result
        assert name in result["error"]
