"""Offline URI and protocol checks for a locally built Xbox adapter."""
from pathlib import Path
import json
import subprocess
import sys

exe = Path(sys.argv[1]).resolve()


def rpc(method, valid=True, **params):
    request = dict(jsonrpc="2.0", id=41, method=method, params=params)
    p = subprocess.run([str(exe)], input=json.dumps(request)+"\n", text=True,
                       encoding="utf8", capture_output=True, timeout=10)
    value = json.loads(p.stdout)
    assert value["id"] == 41 and value["jsonrpc"] == "2.0"
    assert (p.returncode == 0) == valid and ("error" in value) != valid
    return value.get("result")


assert rpc("initialize")["platform"] == "xbox"
for method in ("install", "client"):
    assert rpc(method, product="9test1234567")["url"] == "msxbox://game/?productId=9TEST1234567"
for product in ("", "../1", "12345", "9TEST1234567&other=1", "9TEST1234567\n"):
    rpc("install", False, product=product)
rpc("getLibrary", False)
rpc("unsupported", False)
print("Xbox package OK")
