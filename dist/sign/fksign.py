#!/usr/bin/env python3
"""
Central Windows code signing for every FK product (DAW, plugins, games, tools).

One tool, the same on a Windows runner and under Linux, only the standard
library. It decides whether a build must be signed (policy.json: product and
track), finds the files Authenticode can sign, signs them through a provider,
verifies every signature and writes a report that travels with the release.

    fksign.py status                                   is signing set up, and how
    fksign.py plan PATH...                             which files would be signed
    fksign.py sign --product KEY --track T PATH...     sign and verify (folders or files)
    fksign.py verify --product KEY --track T --version V --out DIR FILE...
                                                       final check of the packages, writes
                                                       <product>-<version>-windows.signing.json

Exit code 0: signed, or signing is not required. 1: signing is required for this
product and track and did not fully succeed - the caller must stop the release.

Settings come from the environment (no secrets among them):

    FK_SIGN_PROVIDER    azure-artifact-signing | pkcs12 | none      (default: none)
    FK_SIGN_ENDPOINT    e.g. https://weu.codesigning.azure.net      (Azure)
    FK_SIGN_ACCOUNT     name of the Artifact Signing account        (Azure)
    FK_SIGN_PROFILE     name of the certificate profile             (Azure)
    FK_SIGN_PUBLISHER   expected common name of the signer; a signature of
                        anyone else is a third-party file and stays as it is
    FK_SIGN_ENFORCE     1: "required" really blocks. Empty or 0: rollout, a
                        failure is reported but the build goes on unsigned
    FK_SIGN_MODE        off | optional | required: overrides policy.json
    FK_SIGN_TIMESTAMP_URL   RFC 3161 service (default: Microsoft's)
    FK_SIGN_STATE       folder for the records between sign and verify

Azure sign-in is whatever the runner already has: `az login` through GitHub
OIDC (azure/login), nothing stored. See README.md in this folder.

The provider is one class with `configured()` and `sign(files)`; another
service is another class (PROVIDERS), nothing else changes.
"""

from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPORT_FORMAT = "fk-signing-report/1"
DEFAULT_TIMESTAMP_URL = "http://timestamp.acs.microsoft.com"
WINDOWS = os.name == "nt"

#: Tracks of the pipeline plus the names the policy also knows.
MODES = ("off", "optional", "required")


class SignError(Exception):
    """Signing or verifying failed. `transient`: trying again may help."""

    def __init__(self, message: str, transient: bool = False):
        super().__init__(message)
        self.transient = transient


def say(text: str) -> None:
    print(f"    {text}", flush=True)


def warn(text: str) -> None:
    print(f"    WARNUNG: {text}", file=sys.stderr, flush=True)
    if os.environ.get("GITHUB_ACTIONS"):
        print(f"::warning::{text}", flush=True)


def error(text: str) -> None:
    print(f"    FEHLER: {text}", file=sys.stderr, flush=True)
    if os.environ.get("GITHUB_ACTIONS"):
        print(f"::error::{text}", flush=True)


def scrub(text: str) -> str:
    """Output of a tool, safe for logs: no tokens, no secrets."""
    for name in ("AZURE_CLIENT_SECRET", "FK_SIGN_TOKEN", "FK_SIGN_PKCS12_PASSWORD"):
        value = os.environ.get(name)
        if value:
            text = text.replace(value, "***")
    return re.sub(r"eyJ[0-9A-Za-z_-]{10,}\.[0-9A-Za-z_-]{10,}\.[0-9A-Za-z_-]*", "***", text)


# --- Which files -----------------------------------------------------------


def file_kind(path: Path) -> str:
    """
    "pe" (exe, dll, the binary inside a .vst3 bundle, ...), "msi" or "" - from
    the content, never from the name: a .zip is not signable, a .vst3 file is.
    """
    try:
        with path.open("rb") as handle:
            head = handle.read(64)
            if head[:8] == b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1":
                return "msi" if path.suffix.lower() in (".msi", ".msp") else ""
            if len(head) < 64 or head[:2] != b"MZ":
                return ""
            handle.seek(struct.unpack_from("<I", head, 0x3C)[0])
            return "pe" if handle.read(4) == b"PE\0\0" else ""
    except OSError:
        return ""


def has_signature(path: Path) -> bool:
    """A PE file carries an Authenticode signature (certificate table not empty)."""
    try:
        with path.open("rb") as handle:
            head = handle.read(64)
            pe = struct.unpack_from("<I", head, 0x3C)[0]
            handle.seek(pe + 24)
            magic = struct.unpack("<H", handle.read(2))[0]
            # Data directory 4 (certificate table): PE32 at +128, PE32+ at +144.
            handle.seek(pe + 24 + (144 if magic == 0x20B else 128))
            _address, size = struct.unpack("<II", handle.read(8))
            return size > 0
    except (OSError, struct.error):
        return False


def discover(paths: list[str]) -> list[Path]:
    """Signable files below the given files and folders, each once, sorted."""
    found: dict[Path, None] = {}
    for raw in paths:
        path = Path(raw)
        if not path.exists():
            raise SignError(f"nicht gefunden: {raw}")
        candidates = sorted(p for p in path.rglob("*") if p.is_file()) if path.is_dir() else [path]
        for candidate in candidates:
            if file_kind(candidate):
                found[candidate.resolve()] = None
    return list(found)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


# --- Policy ----------------------------------------------------------------


def load_policy(path: Path | None = None) -> dict:
    return json.loads((path or HERE / "policy.json").read_text(encoding="utf-8"))


def decide(policy: dict, product: str, track: str, env=os.environ) -> tuple[str, bool]:
    """
    (mode, blocking) for one product and track. mode: off | optional |
    required. blocking: a failure stops the build - only with "required" and
    the switch FK_SIGN_ENFORCE (or "enforce" in policy.json) on.
    """
    mode = policy.get("tracks", {}).get(track, policy.get("default", "required"))
    own = policy.get("products", {}).get(product, {})
    if own.get("enabled") is False:
        mode = "off"
    mode = own.get("tracks", {}).get(track, mode)
    override = env.get("FK_SIGN_MODE", "").strip().lower()
    if override:
        if override not in MODES:
            raise SignError(f"FK_SIGN_MODE: {override!r} ist nicht off, optional oder required")
        mode = override
    if mode not in MODES:
        raise SignError(f"policy.json: {mode!r} ist nicht off, optional oder required")
    flag = env.get("FK_SIGN_ENFORCE", "").strip().lower()
    enforce = flag in ("1", "true", "yes", "on") if flag else bool(policy.get("enforce", False))
    return mode, mode == "required" and enforce


# --- Running tools ---------------------------------------------------------


def run(command: list[str], *, timeout: int = 600, env: dict | None = None) -> tuple[int, str]:
    try:
        done = subprocess.run(  # noqa: S603 - fixed tools, arguments as a list
            command, capture_output=True, timeout=timeout, env=env, encoding="utf-8", errors="replace"
        )
    except FileNotFoundError as exc:
        raise SignError(f"Werkzeug fehlt: {command[0]}") from exc
    except subprocess.TimeoutExpired as exc:
        raise SignError(f"{Path(command[0]).name}: keine Antwort nach {timeout} s", True) from exc
    return done.returncode, scrub((done.stdout or "") + (done.stderr or ""))


_TRANSIENT = re.compile(
    r"timed? ?out|timestamp|temporar|503|502|504|429|connection|could not be reached|"
    r"network|unreachable|reset by peer|name resolution|0x80072ee|0x800704c7",
    re.I,
)
_DENIED = re.compile(r"\b403\b|forbidden|unauthori[sz]ed|\b401\b|access denied|AADSTS", re.I)


def classify(output: str) -> SignError:
    """A tool's error output as a SignError that says what kind of failure it is."""
    tail = " | ".join(line.strip() for line in output.strip().splitlines()[-6:])[:600]
    if _DENIED.search(output):
        return SignError(f"keine Berechtigung beim Signierdienst: {tail}")
    if _TRANSIENT.search(output):
        return SignError(f"Signierdienst oder Zeitstempel nicht erreichbar: {tail}", True)
    return SignError(f"Signieren fehlgeschlagen: {tail}")


# --- Providers -------------------------------------------------------------


class Provider:
    name = "none"

    def __init__(self, env=os.environ):
        self.env = env
        self.timestamp_url = env.get("FK_SIGN_TIMESTAMP_URL", DEFAULT_TIMESTAMP_URL).strip()

    def configured(self) -> tuple[bool, str]:
        return False, "kein Signierdienst eingestellt (FK_SIGN_PROVIDER)"

    def describe(self) -> dict:
        return {"provider": self.name}

    def sign(self, files: list[Path]) -> None:
        raise SignError("kein Signierdienst eingestellt")


class AzureArtifactSigning(Provider):
    """
    Microsoft Azure Artifact Signing (formerly Trusted Signing). On Windows
    with SignTool and Microsoft's dlib - the supported way; elsewhere with
    jsign (storetype TRUSTEDSIGNING) and a token of the signed-in `az`.
    The private key never leaves Microsoft's HSM; only digests are sent.
    """

    name = "azure-artifact-signing"
    _CREDENTIALS = (
        "EnvironmentCredential", "WorkloadIdentityCredential", "ManagedIdentityCredential",
        "SharedTokenCacheCredential", "VisualStudioCredential", "VisualStudioCodeCredential",
        "AzureCliCredential", "AzurePowerShellCredential", "AzureDeveloperCliCredential",
        "InteractiveBrowserCredential",
    )  # fmt: skip

    def __init__(self, env=os.environ):
        super().__init__(env)
        self.endpoint = env.get("FK_SIGN_ENDPOINT", "").strip().rstrip("/")
        self.account = env.get("FK_SIGN_ACCOUNT", "").strip()
        self.profile = env.get("FK_SIGN_PROFILE", "").strip()

    def configured(self) -> tuple[bool, str]:
        missing = [
            name
            for name, value in (
                ("FK_SIGN_ENDPOINT", self.endpoint),
                ("FK_SIGN_ACCOUNT", self.account),
                ("FK_SIGN_PROFILE", self.profile),
            )
            if not value
        ]
        if missing:
            return False, "nicht eingerichtet, es fehlt " + ", ".join(missing)
        if not self.endpoint.startswith("https://") or ".codesigning.azure.net" not in self.endpoint:
            return False, f"FK_SIGN_ENDPOINT ist keine Adresse des Dienstes: {self.endpoint}"
        return True, f"{self.account}/{self.profile} über {self.endpoint}"

    def describe(self) -> dict:
        return {
            "provider": self.name,
            "endpoint": self.endpoint,
            "account": self.account,
            "profile": self.profile,
        }

    def sign(self, files: list[Path]) -> None:
        self._login()
        if WINDOWS:
            self._sign_signtool(files)
        else:
            self._sign_jsign(files)

    def _login(self) -> None:
        """
        On GitHub Actions: sign `az` in now, with a fresh OIDC token of this job
        (no stored secret). A login at the start of the job would be too old
        after an hour of building - the token it rests on lives minutes. The
        workflow passes ACTIONS_ID_TOKEN_REQUEST_URL/_TOKEN to this step (see
        README.md). Without them the sign-in the machine already has is used.
        """
        url = self.env.get("ACTIONS_ID_TOKEN_REQUEST_URL", "")
        bearer = self.env.get("ACTIONS_ID_TOKEN_REQUEST_TOKEN", "")
        client, tenant = self.env.get("AZURE_CLIENT_ID", ""), self.env.get("AZURE_TENANT_ID", "")
        if not (url and bearer and client and tenant) or self.env.get("AZURE_CLIENT_SECRET"):
            return
        import urllib.error
        import urllib.parse
        import urllib.request

        if urllib.parse.urlsplit(url).scheme != "https":
            raise SignError("ACTIONS_ID_TOKEN_REQUEST_URL ist keine https-Adresse")
        request = urllib.request.Request(  # noqa: S310 - https checked above
            url + ("&" if "?" in url else "?") + "audience=api%3A%2F%2FAzureADTokenExchange",
            headers={"Authorization": f"Bearer {bearer}", "Accept": "application/json"},
        )
        try:
            with urllib.request.urlopen(request, timeout=30) as response:  # noqa: S310
                token = json.load(response)["value"]
        except (urllib.error.URLError, TimeoutError, KeyError, ValueError) as exc:
            raise SignError(f"GitHub gab kein OIDC-Token (id-token: write gesetzt?): {exc}", True) from exc
        az = shutil.which("az") or "az"
        code, output = run([az, "login", "--service-principal", "--username", client, "--tenant", tenant,
                            "--federated-token", token, "--allow-no-subscriptions", "--output", "none"],
                           timeout=180)  # fmt: skip
        if code != 0:
            raise classify(output.replace(token, "***"))

    # Windows: SignTool + Azure.CodeSigning.Dlib.dll
    def _signtool(self) -> str:
        given = self.env.get("FK_SIGN_SIGNTOOL", "").strip()
        if given:
            return given
        kits = Path(self.env.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Windows Kits/10/bin"
        tools = sorted(kits.glob("10.*/x64/signtool.exe"), key=lambda p: _version(p.parts[-3]))
        # The dlib needs SignTool of SDK 10.0.22621 or newer.
        tools = [t for t in tools if _version(t.parts[-3]) >= (10, 0, 22621)]
        if not tools:
            raise SignError("signtool.exe (Windows SDK ab 10.0.22621) nicht gefunden; FK_SIGN_SIGNTOOL setzen")
        return str(tools[-1])

    def _dlib(self) -> str:
        given = self.env.get("FK_SIGN_DLIB", "").strip()
        if not given or not Path(given).is_file():
            raise SignError(
                "Azure.CodeSigning.Dlib.dll nicht gefunden: FK_SIGN_DLIB auf die Datei aus dem "
                "NuGet-Paket Microsoft.ArtifactSigning.Client setzen (siehe README.md)"
            )
        return given

    def _sign_signtool(self, files: list[Path]) -> None:
        # Only the sign-in the runner has: az (OIDC through azure/login), or the
        # environment if a client secret is set (older setup). Everything else
        # is left out so no time is lost trying it.
        allowed = {"EnvironmentCredential"} if self.env.get("AZURE_CLIENT_SECRET") else {"AzureCliCredential"}
        metadata = {
            "Endpoint": self.endpoint,
            "CodeSigningAccountName": self.account,
            "CertificateProfileName": self.profile,
            "ExcludeCredentials": [c for c in self._CREDENTIALS if c not in allowed],
        }
        if self.env.get("GITHUB_RUN_ID"):
            metadata["CorrelationId"] = f"gh-{self.env.get('GITHUB_REPOSITORY', '')}-{self.env['GITHUB_RUN_ID']}"
        with tempfile.TemporaryDirectory(prefix="fksign-") as tmp:
            meta = Path(tmp) / "metadata.json"
            meta.write_text(json.dumps(metadata), encoding="utf-8")
            command = [self._signtool(), "sign", "/v", "/fd", "SHA256", "/tr", self.timestamp_url,
                       "/td", "SHA256", "/dlib", self._dlib(), "/dmdf", str(meta)]  # fmt: skip
            code, output = run(command + [str(f) for f in files], timeout=900)
        if code != 0:
            raise classify(output)

    # Linux/macOS: jsign
    def _token(self) -> str:
        token = self.env.get("FK_SIGN_TOKEN", "").strip()
        if token:
            return token
        code, output = run([shutil.which("az") or "az", "account", "get-access-token", "--resource",
                            "https://codesigning.azure.net", "--query", "accessToken", "-o", "tsv"],
                           timeout=120)  # fmt: skip
        if code != 0 or not output.strip():
            raise SignError("keine Berechtigung: az ist nicht angemeldet (azure/login) oder darf nicht signieren")
        return output.strip().splitlines()[-1]

    def _sign_jsign(self, files: list[Path]) -> None:
        jsign = self.env.get("FK_SIGN_JSIGN", "jsign")
        env = dict(os.environ, FK_SIGN_TOKEN=self._token())
        # One call for all files; the token goes through the environment, not the command line.
        command = [jsign, "--storetype", "TRUSTEDSIGNING", "--keystore", self.endpoint.removeprefix("https://"),
                   "--storepass", "env:FK_SIGN_TOKEN", "--alias", f"{self.account}/{self.profile}",
                   "--alg", "SHA-256", "--tsaurl", self.timestamp_url, "--tsmode", "RFC3161",
                   "--tsretries", "3", "--replace"]  # fmt: skip
        code, output = run(command + [str(f) for f in files], timeout=900, env=env)
        if code != 0:
            raise classify(output.replace(env["FK_SIGN_TOKEN"], "***"))


class Pkcs12(Provider):
    """
    A certificate in a .p12 file, signed with osslsigncode. For test runs with
    a self-made certificate and as the way to another certificate authority
    that hands out files. Never for the production key of a public release:
    since 2023 those keys must live in hardware or a service.
    """

    name = "pkcs12"

    def configured(self) -> tuple[bool, str]:
        store = self.env.get("FK_SIGN_PKCS12", "").strip()
        if not store or not Path(store).is_file():
            return False, "nicht eingerichtet, es fehlt FK_SIGN_PKCS12 (Datei)"
        if not shutil.which(self.env.get("FK_SIGN_OSSLSIGNCODE", "osslsigncode")):
            return False, "osslsigncode fehlt"
        return True, f"Zertifikatsdatei {Path(store).name}"

    def sign(self, files: list[Path]) -> None:
        tool = self.env.get("FK_SIGN_OSSLSIGNCODE", "osslsigncode")
        for path in files:
            target = path.with_name(path.name + ".fksign-tmp")
            command = [tool, "sign", "-pkcs12", self.env["FK_SIGN_PKCS12"], "-h", "sha256",
                       "-in", str(path), "-out", str(target)]  # fmt: skip
            if self.env.get("FK_SIGN_PKCS12_PASSWORD") is not None:
                command += ["-pass", self.env["FK_SIGN_PKCS12_PASSWORD"]]
            if self.timestamp_url:
                command += ["-ts", self.timestamp_url]
            code, output = run(command)
            if code != 0 or not target.exists():
                target.unlink(missing_ok=True)
                raise classify(output)
            os.replace(target, path)


PROVIDERS = {cls.name: cls for cls in (Provider, AzureArtifactSigning, Pkcs12)}


def provider_from(env=os.environ) -> Provider:
    name = env.get("FK_SIGN_PROVIDER", "").strip().lower()
    if not name:  # the settings of before this tool: endpoint set means Azure
        name = "azure-artifact-signing" if env.get("FK_SIGN_ENDPOINT") else "none"
    if name not in PROVIDERS:
        raise SignError(f"FK_SIGN_PROVIDER: {name!r} kenne ich nicht ({', '.join(PROVIDERS)})")
    return PROVIDERS[name](env)


def _version(text: str) -> tuple:
    return tuple(int(n) for n in re.findall(r"\d+", text))


# --- Verifying -------------------------------------------------------------

_PS_VERIFY = (
    "$s = Get-AuthenticodeSignature -LiteralPath $args[0]; "
    "[pscustomobject]@{ status = [string]$s.Status; message = $s.StatusMessage; "
    "subject = $s.SignerCertificate.Subject; issuer = $s.SignerCertificate.Issuer; "
    "thumbprint = $s.SignerCertificate.Thumbprint; "
    "tsa = $s.TimeStamperCertificate.Subject } | ConvertTo-Json -Compress | "
    # Base64: the publisher's name has an umlaut, and the console's code page must not touch it.
    "ForEach-Object { 'FKSIGN:' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($_)) }"
)


def common_name(subject: str) -> str:
    match = re.search(r"(?:^|[,/]\s*)CN\s*=\s*(\"[^\"]+\"|[^,/]+)", subject or "")
    return match.group(1).strip().strip('"') if match else ""


def unescape(text: str) -> str:
    """osslsigncode prints non-ASCII bytes of a name as \\xC3\\xA4: back to text (UTF-8)."""

    def decode(match):
        raw = bytes(int(pair, 16) for pair in re.findall(r"\\x([0-9A-Fa-f]{2})", match.group(0)))
        return raw.decode("utf-8", errors="replace")

    return re.sub(r"(?:\\x[0-9A-Fa-f]{2})+", decode, text)


def same_name(a: str, b: str) -> bool:
    """Names compared as a person reads them: composed or decomposed umlauts, any case."""
    import unicodedata

    def norm(value):
        return " ".join(unicodedata.normalize("NFC", value).casefold().split())

    return norm(a) == norm(b)


def verify_file(path: Path, env=os.environ) -> dict:
    """
    {state, subject, issuer, thumbprint, timestamped, timestamp, detail} with
    state valid | unsigned | invalid. Windows asks the system (the same answer
    a customer's machine gives); elsewhere osslsigncode.
    """
    if WINDOWS:
        shell = shutil.which("pwsh") or shutil.which("powershell") or "powershell"
        code, output = run([shell, "-NoProfile", "-NonInteractive", "-Command", _PS_VERIFY, str(path)], timeout=120)
        try:
            import base64

            packed = re.search(r"FKSIGN:([A-Za-z0-9+/=]+)", output)
            data = json.loads(base64.b64decode(packed.group(1)).decode("utf-8"))
        except (ValueError, AttributeError) as exc:
            raise SignError(f"Prüfung von {path.name} gab keine Antwort: {output[-200:]}") from exc
        status = data.get("status", "")
        state = "valid" if status == "Valid" else "unsigned" if status == "NotSigned" else "invalid"
        return {
            "state": state,
            "subject": data.get("subject") or "",
            "issuer": data.get("issuer") or "",
            "thumbprint": data.get("thumbprint") or "",
            "timestamped": bool(data.get("tsa")),
            "timestamp": "",
            "detail": "" if state == "valid" else (data.get("message") or status),
        }
    if file_kind(path) == "pe" and not has_signature(path):
        return {"state": "unsigned", "subject": "", "issuer": "", "thumbprint": "",
                "timestamped": False, "timestamp": "", "detail": ""}  # fmt: skip
    tool = env.get("FK_SIGN_OSSLSIGNCODE", "osslsigncode")
    command = [tool, "verify", "-in", str(path)]
    if env.get("FK_SIGN_CAFILE"):  # a test certificate's own root
        command += ["-CAfile", env["FK_SIGN_CAFILE"], "-TSA-CAfile", env["FK_SIGN_CAFILE"]]
    code, output = run(command, timeout=120)
    output = unescape(output)
    if "No signature found" in output or "does not have any embedded signature" in output:
        state = "unsigned"
    else:
        state = "valid" if code == 0 and "Signature verification: ok" in output else "invalid"
    subject = re.search(r"Signer #0:\s*\n\s*Subject:\s*(.+)", output)
    issuer = re.search(r"Signer #0:\s*\n\s*Subject:.+\n\s*Issuer\s*:\s*(.+)", output)
    stamp = re.search(r"Timestamp time:\s*(.+)", output)
    return {
        "state": state,
        "subject": subject.group(1).strip() if subject else "",
        "issuer": issuer.group(1).strip() if issuer else "",
        "thumbprint": "",
        "timestamped": bool(stamp),
        "timestamp": stamp.group(1).strip() if stamp else "",
        "detail": "" if state == "valid" else " | ".join(output.strip().splitlines()[-3:])[:300],
    }


def is_ours(result: dict, publisher: str) -> bool:
    """A valid signature of our publisher (any valid one if no name is set)."""
    if result["state"] != "valid":
        return False
    return not publisher or same_name(common_name(result["subject"]), publisher)


# --- sign ------------------------------------------------------------------


def state_dir(product: str, given: str = "", env=os.environ) -> Path:
    base = given or env.get("FK_SIGN_STATE") or str(Path(tempfile.gettempdir()) / "fk-sign-state")
    path = Path(base) / re.sub(r"[^A-Za-z0-9._-]", "_", product or "unbekannt")
    path.mkdir(parents=True, exist_ok=True)
    return path


class Lock:
    """One signing run per product at a time on this machine (no double signing)."""

    def __init__(self, folder: Path, wait: int = 900):
        self.path, self.wait = folder / "lock", wait

    def __enter__(self):
        deadline = time.monotonic() + self.wait
        while True:
            try:
                handle = os.open(self.path, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
                os.write(handle, str(os.getpid()).encode())
                os.close(handle)
                return self
            except FileExistsError:
                # A lock older than the longest run is a leftover of a killed process.
                try:
                    if time.time() - self.path.stat().st_mtime > 3600:
                        self.path.unlink(missing_ok=True)
                        continue
                except OSError:
                    continue
                if time.monotonic() > deadline:
                    raise SignError("ein anderer Signierlauf für dieses Produkt läuft noch") from None
                time.sleep(2)

    def __exit__(self, *exc):
        self.path.unlink(missing_ok=True)


def sign_paths(paths, *, product, track, policy=None, provider=None, env=os.environ,
               state="", verify=verify_file, sleep=time.sleep, attempts=3) -> tuple[bool, list[dict]]:  # fmt: skip
    """
    Sign every signable file below `paths` and verify it. Returns (ok, records).
    ok is False only when the policy makes signing blocking and something is
    not signed - then the caller stops. Records are appended to the state
    folder; `verify` (final_report) puts them into the report.
    """
    policy = policy if policy is not None else load_policy()
    mode, blocking = decide(policy, product, track, env)
    files = discover(paths)
    publisher = env.get("FK_SIGN_PUBLISHER", "").strip()
    if mode == "off":
        say(f"Signieren: aus für {product} ({track}), {len(files)} Datei(en) unsigniert")
        return True, []
    provider = provider or provider_from(env)
    ready, why = provider.configured()
    records: list[dict] = []
    folder = state_dir(product, state, env)

    def record(path, action, result=None, before="", err=""):
        records.append({
            "file": path.name, "path": str(path), "kind": file_kind(path), "action": action,
            "sha256_before": before, "sha256": sha256(path),
            "state": (result or {}).get("state", "unsigned"),
            "subject": (result or {}).get("subject", ""), "issuer": (result or {}).get("issuer", ""),
            "thumbprint": (result or {}).get("thumbprint", ""),
            "timestamped": (result or {}).get("timestamped", False),
            "timestamp": (result or {}).get("timestamp", ""), "error": err,
            "at": dt.datetime.now(dt.timezone.utc).isoformat(timespec="seconds"),
        })  # fmt: skip

    failures: list[str] = []
    with Lock(folder):
        todo: list[tuple[Path, str]] = []
        for path in files:
            current = verify(path)
            if current["state"] == "valid" and is_ours(current, publisher):
                record(path, "already-signed", current)  # a repeated run signs nothing twice
            elif current["state"] == "valid":
                record(path, "third-party", current)  # someone else's library stays as shipped
            elif current["state"] == "invalid" and not ready:
                record(path, "failed", current, err=current["detail"])
                failures.append(f"{path.name}: ungültige Signatur ({current['detail']})")
            else:
                todo.append((path, sha256(path)))
        if todo and not ready:
            for path, before in todo:
                record(path, "unsigned", err=why)
            failures.append(f"{len(todo)} Datei(en) unsigniert: {why}")
        elif todo:
            problem = None
            for attempt in range(1, attempts + 1):
                try:
                    provider.sign([path for path, _ in todo])
                    problem = None
                    break
                except SignError as exc:
                    problem = exc
                    if not exc.transient or attempt == attempts:
                        break
                    warn(f"Versuch {attempt} von {attempts}: {exc}")
                    sleep(15 * attempt)
            require_stamp = env.get("FK_SIGN_REQUIRE_TIMESTAMP", "1") not in ("0", "false", "no")
            for path, before in todo:
                result = verify(path)
                reason = ""
                if result["state"] != "valid":
                    reason = str(problem) if problem else (result["detail"] or "nicht signiert")
                elif publisher and not is_ours(result, publisher):
                    reason = f"signiert von {common_name(result['subject'])!r}, erwartet {publisher!r}"
                elif require_stamp and not result["timestamped"]:
                    # Without a timestamp the signature ends with the certificate (3 days at Azure).
                    reason = "Signatur ohne Zeitstempel"
                record(path, "failed" if reason else "signed", result, before, reason)
                if reason:
                    failures.append(f"{path.name}: {reason}")
        with (folder / "records.jsonl").open("a", encoding="utf-8") as handle:
            for row in records:
                handle.write(json.dumps(row) + "\n")

    counts = {a: sum(1 for r in records if r["action"] == a) for a in ("signed", "already-signed", "third-party")}
    say(f"Signieren ({provider.name}, {mode}): {counts['signed']} signiert, "
        f"{counts['already-signed']} schon signiert, {counts['third-party']} von Dritten")  # fmt: skip
    for text in failures:
        (error if blocking else warn)(text)
    if failures and not blocking:
        warn("Signieren nicht vollständig, der Lauf geht unsigniert weiter"
             + (" (Pflicht ist noch nicht eingeschaltet: FK_SIGN_ENFORCE)." if mode == "required" else "."))  # fmt: skip
    return not (failures and blocking), records


# --- verify (final check and report) ---------------------------------------


def _check_package(path: Path, publisher: str, verify) -> dict:
    """One finished package: the file itself if signable, the programs inside a .zip otherwise."""
    entry = {"filename": path.name, "sha256": sha256(path), "size_bytes": path.stat().st_size,
             "kind": file_kind(path) or path.suffix.lower().lstrip("."), "state": "none",
             "checked": 0, "unsigned": [], "subject": "", "timestamp": "", "timestamped": False}  # fmt: skip
    results: list[tuple[str, dict]] = []
    if file_kind(path):
        results.append((path.name, verify(path)))
    elif zipfile.is_zipfile(path):
        with tempfile.TemporaryDirectory(prefix="fksign-") as tmp, zipfile.ZipFile(path) as archive:
            for number, member in enumerate(archive.infolist()):
                if member.is_dir():
                    continue
                with archive.open(member) as source:
                    if source.read(2) != b"MZ":
                        continue
                # Extracted under a name of ours: nothing in the archive chooses the path.
                target = Path(tmp) / f"{number}{Path(member.filename).suffix[:8]}"
                with archive.open(member) as source, target.open("wb") as sink:
                    shutil.copyfileobj(source, sink)
                if file_kind(target):
                    results.append((member.filename, verify(target)))
    else:
        entry["state"] = "not-applicable"  # e.g. a .tar.gz of a Linux build
        return entry
    entry["checked"] = len(results)
    ours = [r for _, r in results if is_ours(r, publisher)]
    entry["unsigned"] = [name for name, r in results if r["state"] != "valid"]
    if ours:
        entry.update(subject=ours[0]["subject"], timestamp=ours[0]["timestamp"],
                     timestamped=all(r["timestamped"] for r in ours))  # fmt: skip
    entry["state"] = "signed" if results and not entry["unsigned"] and ours else "none"
    return entry


def final_report(files, *, product, track, version, out, policy=None, env=os.environ,
                 state="", verify=verify_file, provider=None) -> tuple[bool, dict]:  # fmt: skip
    """
    The last check before a release leaves the build: every package verified
    again as it will be downloaded, SHA-256 of the final files, everything
    that was signed on the way. Writes the report; returns (ok, report).
    """
    policy = policy if policy is not None else load_policy()
    mode, blocking = decide(policy, product, track, env)
    provider = provider or provider_from(env)
    publisher = env.get("FK_SIGN_PUBLISHER", "").strip()
    folder = state_dir(product, state, env)
    journal = folder / "records.jsonl"
    records = [json.loads(line) for line in journal.read_text(encoding="utf-8").splitlines()] if journal.exists() else []
    packages = [_check_package(Path(f), publisher, verify) for f in files] if mode != "off" else [
        {"filename": Path(f).name, "sha256": sha256(Path(f)), "size_bytes": Path(f).stat().st_size,
         "kind": "", "state": "none", "checked": 0, "unsigned": [], "subject": "", "timestamp": "",
         "timestamped": False} for f in files]  # fmt: skip
    relevant = [p for p in packages if p["state"] != "not-applicable"]
    failed = [r for r in records if r["action"] in ("failed", "unsigned")]
    signed = bool(relevant) and all(p["state"] == "signed" for p in relevant)
    result = "off" if mode == "off" else "signed" if signed and not failed else "failed" if blocking else "unsigned"
    report = {
        "report": REPORT_FORMAT,
        "product": product, "version": version, "track": track,
        "policy": {"mode": mode, "blocking": blocking},
        **provider.describe(),
        "publisher_expected": publisher,
        "result": result,
        "created_at": dt.datetime.now(dt.timezone.utc).isoformat(timespec="seconds"),
        "ci": {k: env.get(v, "") for k, v in (("repository", "GITHUB_REPOSITORY"), ("run_id", "GITHUB_RUN_ID"),
                                               ("run_attempt", "GITHUB_RUN_ATTEMPT"), ("commit", "GITHUB_SHA"),
                                               ("ref", "GITHUB_REF"), ("actor", "GITHUB_ACTOR"))},
        "packages": packages,
        "files": [{k: v for k, v in r.items() if k != "path"} for r in records],
        "signatures_used": sum(1 for r in records if r["action"] == "signed"),
        "errors": [f"{r['file']}: {r['error']}" for r in failed]
        + [f"{p['filename']}: ohne gültige Signatur: {', '.join(p['unsigned'][:5])}" for p in relevant if p["unsigned"]]
        + [f"{p['filename']}: nicht von {publisher or 'uns'} signiert" for p in relevant
           if p["state"] != "signed" and not p["unsigned"] and mode != "off"],
    }  # fmt: skip
    if report["ci"]["run_id"]:
        server = env.get("GITHUB_SERVER_URL", "https://github.com")
        report["ci"]["run_url"] = f"{server}/{report['ci']['repository']}/actions/runs/{report['ci']['run_id']}"
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    target = out / f"{product}-{version}-windows.signing.json"
    target.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    journal.unlink(missing_ok=True)
    say(f"Signaturprüfung {product} {version} ({track}): {result} -> {target.name}")
    for text in report["errors"]:
        (error if blocking else warn)(text)
    return result != "failed", report


# --- Command line ----------------------------------------------------------


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("status")
    plan = sub.add_parser("plan")
    plan.add_argument("paths", nargs="+")
    for name in ("sign", "verify"):
        cmd = sub.add_parser(name)
        cmd.add_argument("--product", required=True)
        cmd.add_argument("--track", required=True)
        cmd.add_argument("--state", default="")
        cmd.add_argument("--policy", default="")
        cmd.add_argument("paths", nargs="+")
        if name == "verify":
            cmd.add_argument("--version", required=True)
            cmd.add_argument("--out", required=True)
    args = parser.parse_args(argv)
    try:
        if args.command == "status":
            provider = provider_from()
            ready, why = provider.configured()
            print(json.dumps({**provider.describe(), "configured": ready, "detail": why,
                              "enforce": decide(load_policy(), "", "stable")[1]}, indent=2))  # fmt: skip
            return 0
        if args.command == "plan":
            for path in discover(args.paths):
                print(f"{file_kind(path)}\t{'signiert' if has_signature(path) else '-'}\t{path}")
            return 0
        policy = load_policy(Path(args.policy)) if args.policy else None
        if args.command == "sign":
            ok, _ = sign_paths(args.paths, product=args.product, track=args.track,
                               policy=policy, state=args.state)  # fmt: skip
        else:
            ok, _ = final_report(args.paths, product=args.product, track=args.track, version=args.version,
                                 out=args.out, policy=policy, state=args.state)  # fmt: skip
        return 0 if ok else 1
    except SignError as exc:
        error(str(exc))
        return 1


if __name__ == "__main__":
    sys.exit(main())
