"""Authenticated read-only GitHub REST transport; never forward token on redirects."""
import os,urllib.request,urllib.error
def gh(path):
    repo=os.environ["GITHUB_REPOSITORY"]
    token=os.environ["GH_TOKEN"]
    request=urllib.request.Request("https://api.github.com/repos/"+repo+"/"+path,headers={"Accept":"application/vnd.github+json","X-GitHub-Api-Version":"2022-11-28","User-Agent":"SandboxV3-CI-OPT2"})
    request.add_unredirected_header("Authorization","Bearer "+token)
    with urllib.request.urlopen(request,timeout=90) as response:
        return response.read()
