"""Use only the existing fixture. Never log transcripts or ephemeral credentials."""
import http.client
import io
import json
from pathlib import Path
import subprocess as sp
import wave

exe = Path("build/AuraScribe Native.app/Contents/MacOS/AuraNative")
fixture = Path("../.aurascribe/benchmarks/memory/fixture.wav").resolve()
model = "parakeet_v3"
with wave.open(str(fixture)) as source:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as dest:
        dest.setparams(source.getparams())
        dest.writeframes(source.readframes(source.getnframes()))
    wave_data = buf.getvalue()
expected = sp.check_output([exe, "--benchmark", model, fixture], text=True, timeout=60).strip()
result = json.loads(sp.check_output([exe, "transcribe", fixture, "--model", model, "--json"], timeout=60))
assert expected and result["transcript"] == expected
assert result["durationMs"] == 6625
print("Direct worker and media CLI matched", len(expected), "characters", flush=True)
requests = [{"jsonrpc":"2.0","id":i,"method":m} for i,m in enumerate(["initialize","tools/list","invalid"])]
output = sp.check_output([exe,"mcp"], input="".join(json.dumps(r)+"\n" for r in requests), text=True, timeout=15)
init, tools, error = map(json.loads,output.splitlines())
assert "resources" in init["result"]["capabilities"] and len(tools["result"]["tools"]) == 5
assert error["error"]["code"] == -32601
print("MCP handshake, five tool schemas and unknown method OK", flush=True)
server = sp.Popen([exe,"serve",model],stdout=sp.PIPE,text=True)
try:
    info = json.loads(server.stdout.readline())
    def post(token, data, status):
        client = http.client.HTTPConnection("127.0.0.1",info["port"],timeout=60)
        try:
            client.request("POST","/transcriptions",body=data,headers={
                "Content-Type":"audio/wav","Authorization":"Bearer "+token})
            response = client.getresponse()
            assert response.status == status, response.status
            return json.loads(response.read())
        finally:
            client.close()
    post("invalid",b"0"*100,401)
    post(info["token"],b"0"*100,415)
    reply = post(info["token"],wave_data,200)
    assert reply["transcript"] == expected and reply["durationMs"] == result["durationMs"]
    print("Loopback API rejected invalid token and audio, valid result matched CLI",flush=True)
finally:
    server.terminate()
    server.wait(timeout=10)
