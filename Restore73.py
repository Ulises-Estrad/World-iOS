"""Restore World Adventure 73 from the GitHub release using Python 3.11+."""
from pathlib import Path, PurePosixPath
import urllib.request, json, hashlib, zipfile, shutil, subprocess, argparse, tempfile, os


def authorization():
    for key in ('GH_TOKEN', 'GITHUB_TOKEN'):
        if os.environ.get(key):
            return os.environ[key]
    if shutil.which('gh'):
        response = subprocess.run(['gh','auth','token','--hostname','github.com'], text=True, capture_output=True)
        if response.returncode == 0 and response.stdout.strip():
            return response.stdout.strip()
    if shutil.which('git'):
        account = 'protocol=https\nhost=github.com\npath=Ulises-Estrad/World-iOS.git\n\n'
        response = subprocess.run(['git','credential','fill'], input=account, text=True, capture_output=True)
        for field in response.stdout.splitlines():
            if field.startswith('password='):
                return field.partition('=')[2]
    raise SystemExit('Sign in to GitHub with repository access, or set GH_TOKEN.')


def restore(index, destination, offline, selected):
    root = Path(destination).resolve()
    if root.exists():
        raise SystemExit("Choose a new destination. Existing saves must stay intact.")
    if not offline:
        if index['repository'] != 'Ulises-Estrad/World-iOS':
            raise ValueError('Unexpected repository')
        token = authorization()
    root.mkdir(parents=True)
    for group, entries in index['groups'].items():
        if selected and group not in selected:
            continue
        if Path(group).name != group:
            raise ValueError(group)
        print('Restoring', group, flush=True)
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            package = Path(tmp) / group
            with package.open('xb') as output:
                for name, expected in entries:
                    if Path(name).name != name:
                        raise ValueError(name)
                    start = output.tell()
                    if offline:
                        with (Path(offline) / name).open('rb') as part:
                            shutil.copyfileobj(part, output, 4194304)
                    else:
                        url = 'https://api.github.com/repos/' + index['repository'] + '/releases/assets/' + str(index['ids'][name])
                        request = urllib.request.Request(url, headers={'Authorization':'Bearer ' + token,'Accept':'application/octet-stream','User-Agent':'World-restore'})
                        # Keep credentials on the GitHub API host.
                        class Redirect(urllib.request.HTTPRedirectHandler):
                            def redirect_request(self, req, fp, code, msg, headers, url):
                                nxt = super().redirect_request(req,fp,code,msg,headers,url)
                                if nxt is not None:
                                    nxt.remove_header('Authorization')
                                return nxt
                        with urllib.request.build_opener(Redirect).open(request,timeout=150) as part:
                            shutil.copyfileobj(part,output,4194304)
                    output.flush()
                    with package.open('rb') as check:
                        check.seek(start)
                        if hashlib.file_digest(check, 'sha256').hexdigest() != expected:
                            raise ValueError('Damaged part: ' + name)
            with zipfile.ZipFile(package) as archive:
                for item in archive.infolist():
                    path = root / item.filename
                    if not path.resolve().is_relative_to(root) or ':' in item.filename or '..' in PurePosixPath(item.filename).parts:
                        raise ValueError(item.filename)
                    if item.is_dir():
                        path.mkdir(exist_ok=True, parents=True)
                    else:
                        path.parent.mkdir(parents=True, exist_ok=True)
                        with archive.open(item) as inp, path.open('xb') as out:
                            shutil.copyfileobj(inp, out, 4194304)
    print('Restore complete:', root)

if __name__ == '__main__':
    index = json.loads(Path(__file__).with_name('Archive73.json').read_bytes())
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination')
    parser.add_argument('--offline', help='Directory containing downloaded parts')
    parser.add_argument('--only', nargs='+', choices=list(index['groups']))
    args = parser.parse_args()
    restore(index, args.destination, args.offline, args.only)
