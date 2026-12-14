"""R3 focused contracts: exact package family and bounded authenticated GET retries."""
import http.client,io,os,socket,ssl,urllib.error
from unittest.mock import patch,MagicMock
import rest
from ucrt64 import PINS,PREFIX,REQUIRED,validate_packages
def expect_fail(fn):
    try:fn()
    except (RuntimeError,OSError,http.client.HTTPException):return
    raise AssertionError("unexpected acceptance")
v={PREFIX+x:PINS.get(x,"installed-version") for x in REQUIRED}
validate_packages(v)
for name in ("gcc","binutils","crt","headers","libwinpthread","winpthreads"):
    wrong=dict(v);wrong[PREFIX+name]="14.0.0.r598.ge3d18511f-1"
    expect_fail(lambda:validate_packages(wrong))
wrong=dict(v);wrong.pop(PREFIX+"gcc");expect_fail(lambda:validate_packages(wrong))
wrong=dict(v);wrong[PREFIX+"unknown"]="1";expect_fail(lambda:validate_packages(wrong))
def http_error(code,headers=None):
    return urllib.error.HTTPError("https://api.github.com/example",code,"fixture",headers or {},io.BytesIO())
def response():
    p=MagicMock();p.__enter__.return_value.read.return_value=b"authenticated bytes";return p
def test(sequence,success,calls,delays):
    with patch.dict(os.environ,{"GITHUB_REPOSITORY":"fixture/repo","GH_TOKEN":"fixture-not-a-real-token"}):
        with patch.object(rest.urllib.request,"urlopen",side_effect=sequence) as open_,patch.object(rest.time,"sleep") as sleep:
            if success:assert rest.gh("actions/runs/1")==b"authenticated bytes"
            else:expect_fail(lambda:rest.gh("actions/runs/1"))
            assert open_.call_count==calls
            assert [c.args[0] for c in sleep.call_args_list]==delays
            for c in open_.call_args_list:
                req=c.args[0]
                assert req.get_method()=="GET" and req.unredirected_hdrs["Authorization"]=="Bearer fixture-not-a-real-token"
                assert "Authorization" not in req.headers
test([http.client.RemoteDisconnected(),response()],True,2,[2])
test([http_error(503),http_error(429,{"Retry-After":"5"}),response()],True,3,[2,5])
test([TimeoutError(),TimeoutError(),TimeoutError()],False,3,[2,4])
test([urllib.error.URLError(socket.gaierror(socket.EAI_AGAIN,"temporary")),response()],True,2,[2])
test([http.client.IncompleteRead(b"partial"),response()],True,2,[2])
for failure in (http_error(401),http_error(403),http_error(404),http_error(422),http_error(429,{"Retry-After":"120"}),
                urllib.error.URLError(ssl.SSLCertVerificationError("fixture cert")),
                urllib.error.URLError(socket.gaierror(socket.EAI_NONAME,"not found"))):
    test([failure],False,1,[])
print("RF1_R3_CONTRACTS_PASS exact_package_family transient_retry_only")

# R4 exact byte-format contract from the authenticated relay run log.
from rf1_recovery import partial_pass_marker
relay="G21_RELAY_CORE_PASS"
core="RPL0_CORE_GCC_MSVC_FOCAL_PASS"
def recorded_output(data):
    return (b'PHASE run TIMEOUT_S 600\n'+data+
            b'\r\n\nCI_OPT2_COMMAND_RESULT {"phase":"run","elapsed_s":0.125,"exit_code":0,"timeout_s":600}\n').decode("utf-8").splitlines()
original=(b'G21_RUNTIME_SPLIT_REDUCED_CAPACITY_PASS displaced=14\r\n'
          b'G21_RUNTIME_MERGE_REDUCED_GEOMETRY_PASS displaced=2\\nG21_RELAY_CORE_PASS')
assert partial_pass_marker(recorded_output(original),relay)
assert partial_pass_marker(recorded_output(relay.encode()),relay)
assert partial_pass_marker(recorded_output(core.encode()),core)
assert not partial_pass_marker(recorded_output(original),core)
for wrong in (original+b'_FAIL',b'ERROR '+original,
              original.replace(b'displaced=2',b'displaced=3'),
              original.replace(b'\\n',b'\\t'),b'prefix '+relay.encode(),
              b'not_'+relay.encode()):
    assert not partial_pass_marker(recorded_output(wrong),relay)
assert not partial_pass_marker([relay]+recorded_output(b'no marker'),relay)
assert not partial_pass_marker(recorded_output(original)[:-1],relay)
# Error in any execution line vetoes even a later intact marker.
for marker,data in ((relay,original),(relay,relay.encode()),(core,core.encode())):
    for error in (b'ERROR',b'ERROR failed',b'ERROR: failed'):
        assert not partial_pass_marker(recorded_output(error+b'\r\n'+data),marker)
        assert not partial_pass_marker(recorded_output(data+b'\r\n'+error),marker)
print("RF1_R4_PARTIAL_MARKER_CONTRACT_PASS literal_backslash_n_exact")
