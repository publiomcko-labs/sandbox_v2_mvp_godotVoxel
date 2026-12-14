"""Authenticated read-only GitHub REST transport; never forward token on redirects.
Bounded retry of transient transport/HTTP failures only. Identity and artifact
authentication remain the caller's responsibility and are never retried away.
"""
import http.client,os,socket,ssl,time,urllib.request,urllib.error
from email.utils import parsedate_to_datetime
from datetime import datetime,timezone

MAX_ATTEMPTS=3
TRANSIENT_HTTP={408,429,500,502,503,504}
MAX_RETRY_DELAY=30

def retryable(exc):
    if isinstance(exc,urllib.error.HTTPError):
        return exc.code in TRANSIENT_HTTP
    if isinstance(exc,urllib.error.URLError):
        exc=exc.reason
    if isinstance(exc,ssl.SSLError):return False
    if isinstance(exc,socket.gaierror):return exc.errno==socket.EAI_AGAIN
    return isinstance(exc,(TimeoutError,ConnectionError,http.client.RemoteDisconnected,
                           http.client.IncompleteRead))

def retry_delay(exc,attempt):
    delay=2**attempt
    if isinstance(exc,urllib.error.HTTPError):
        value=exc.headers.get("Retry-After") if exc.headers else None
        if value:
            try:requested=max(0,float(value))
            except ValueError:
                try:requested=max(0,(parsedate_to_datetime(value).astimezone(timezone.utc)-datetime.now(timezone.utc)).total_seconds())
                except (TypeError,ValueError,OverflowError):return None
            if not requested<=MAX_RETRY_DELAY:return None
            delay=max(delay,requested)
    return delay

def gh(path):
    repo=os.environ["GITHUB_REPOSITORY"]
    token=os.environ["GH_TOKEN"]
    for attempt in range(1,MAX_ATTEMPTS+1):
        request=urllib.request.Request("https://api.github.com/repos/"+repo+"/"+path,headers={"Accept":"application/vnd.github+json","X-GitHub-Api-Version":"2022-11-28","User-Agent":"SandboxV3-CI-OPT2"})
        request.add_unredirected_header("Authorization","Bearer "+token)
        try:
            with urllib.request.urlopen(request,timeout=90) as response:
                return response.read()
        except (OSError,http.client.HTTPException) as exc:
            if attempt==MAX_ATTEMPTS or not retryable(exc):raise
            delay=retry_delay(exc,attempt)
            if delay is None:raise
            # No URL, exception body, credential or signed redirect in telemetry.
            status=exc.code if isinstance(exc,urllib.error.HTTPError) else type(exc).__name__
            print("CI_OPT2_REST_TRANSIENT_RETRY",status,"attempt",attempt+1,"of",MAX_ATTEMPTS,"delay_s",delay,flush=True)
            time.sleep(delay)
    raise RuntimeError("unreachable REST retry state")
