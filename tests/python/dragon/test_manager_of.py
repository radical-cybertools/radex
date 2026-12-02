"""`DragonClient.manager_of`: which of a DDict's managers holds a key.

Dragon chooses a key's manager by hashing the key in the calling process, so a
client can tell which manager a call will wait for before it makes the call.
"""

import pytest
from dragon.data.ddict import DDict

from radex.clients.core import DragonClient

MANAGERS = 4
KEYS = 200


@pytest.fixture(scope="module")
def _four_managers(_requires_dragon_runtime):
    ddict = DDict(
        managers_per_node=MANAGERS,
        n_nodes=1,
        total_mem=MANAGERS * 64 * 1024**2,
        wait_for_keys=True,
        working_set_size=2,
    )
    yield ddict
    ddict.destroy()


@pytest.fixture
def four_managers(_four_managers):
    yield _four_managers
    _four_managers.clear()


def test_every_key_has_one_of_the_managers(four_managers):
    client = DragonClient(descriptor=four_managers.serialize(), timeout=5)
    ids = [client.manager_of(f"key-{i}") for i in range(KEYS)]
    assert all(0 <= m < MANAGERS for m in ids)
    assert len(set(ids)) == MANAGERS
    again = DragonClient(descriptor=four_managers.serialize(), timeout=5)
    assert [again.manager_of(f"key-{i}") for i in range(KEYS)] == ids


def test_a_value_is_stored_by_the_manager_of_its_key(four_managers):
    client = DragonClient(descriptor=four_managers.serialize(), timeout=5)
    expected = [0] * MANAGERS
    for i in range(KEYS):
        key = f"key-{i}"
        client.put_picklable(key, i)
        expected[client.manager_of(key)] += 1
    stored = {s.manager_id: s.num_keys for s in four_managers.stats}
    assert [stored[m] for m in range(MANAGERS)] == expected


def test_manager_of_leaves_the_client_usable(four_managers):
    client = DragonClient(descriptor=four_managers.serialize(), timeout=5)
    for i in range(KEYS):
        client.manager_of(f"key-{i}")
    client.put_picklable("after", b"value")
    assert client.get_picklable("after") == b"value"
