"""
Tests of fksign.py. Run:  python3 -m unittest discover -s dist/sign/tests -v

Most tests use a provider and a verifier of their own (no network, no
certificate). The class RealSignature signs for real with osslsigncode and a
certificate made on the spot; it is skipped where osslsigncode or openssl are
missing (FK_SIGN_OSSLSIGNCODE names the program if it is not on the PATH).
"""

from __future__ import annotations

import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import fksign  # noqa: E402

POLICY = {
    "enforce": True,
    "default": "required",
    "tracks": {"dev": "off", "internal": "optional", "alpha": "required", "beta": "required",
               "stable": "required"},
    "products": {"fk-off": {"enabled": False}, "fk-loose": {"tracks": {"beta": "optional"}}},
}  # fmt: skip
ENV = {"FK_SIGN_PUBLISHER": "FK Test"}
UMLAUT = "FK-TEST UG (haftungsbeschränkt)"  # the real publisher's name has an umlaut, too


def make_pe(path: Path, payload: bytes = b"") -> Path:
    """A minimal valid 64-bit PE file (one section), enough for Authenticode."""
    dos = b"MZ" + b"\0" * 58 + struct.pack("<I", 64)
    coff = struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 240, 0x22)
    optional = struct.pack(
        "<HBBIIIIIQIIHHHHHHIIIIHHQQQQII",
        0x20B, 14, 0, 512, 0, 0, 0x1000, 0x1000, 0x140000000, 0x1000, 512,
        6, 0, 0, 0, 6, 0, 0, 0x2000, 512, 0, 3, 0x8160, 0x100000, 0x1000, 0x100000, 0x1000, 0, 16,
    ) + b"\0" * (16 * 8)  # fmt: skip
    section = b".text\0\0\0" + struct.pack("<IIIIIIHHI", 512, 0x1000, 512, 512, 0, 0, 0, 0, 0x60000020)
    headers = (dos + b"PE\0\0" + coff + optional + section).ljust(512, b"\0")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(headers + (b"\xc3" + payload).ljust(512, b"\0")[:512])
    return path


class FakeSigner(fksign.Provider):
    """Marks files as signed in a set the fake verifier reads."""

    name = "fake"

    def __init__(self, fail=None, ready=True, skip=()):
        super().__init__({})
        self.signed: set[str] = set()
        self.calls: list[list[str]] = []
        self.fail = list(fail or [])  # errors raised by the next calls, in order
        self.ready, self.skip = ready, set(skip)

    def configured(self):
        return (True, "fake") if self.ready else (False, "nicht eingerichtet")

    def sign(self, files):
        self.calls.append([f.name for f in files])
        if self.fail:
            raise self.fail.pop(0)
        self.signed.update(str(f) for f in files if f.name not in self.skip)


def fake_verify(signer, *, others=(), broken=(), stamp=True, subject="CN=FK Test, O=FK Test"):
    def verify(path):
        base = {"issuer": "CN=Test CA", "thumbprint": "", "timestamp": "", "detail": ""}
        if path.name in broken:
            return {**base, "state": "invalid", "subject": "", "timestamped": False, "detail": "hash mismatch"}
        if path.name in others:
            return {**base, "state": "valid", "subject": "CN=Someone Else", "timestamped": True}
        if str(path) in signer.signed:
            return {**base, "state": "valid", "subject": subject, "timestamped": stamp}
        return {**base, "state": "unsigned", "subject": "", "timestamped": False}

    return verify


class Case(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="fksign-test-"))
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)
        self.state = str(self.tmp / "state")

    def bundle(self) -> Path:
        """A stage folder as package-windows.ps1 builds it: program, VST3 bundle, texts."""
        stage = self.tmp / "stage" / "FK Rig"
        make_pe(stage / "FK Rig.exe", b"a")
        make_pe(stage / "FK Rig.vst3" / "Contents" / "x86_64-win" / "FK Rig.vst3", b"b")
        (stage / "FK Rig.vst3" / "Contents" / "Resources").mkdir(parents=True, exist_ok=True)
        (stage / "FK Rig.vst3" / "Contents" / "Resources" / "moduleinfo.json").write_text("{}")
        (stage / "README.txt").write_text("text")
        return stage

    def sign(self, paths, signer, track="stable", product="fk-rig", env=None, **kw):
        kw.setdefault("verify", fake_verify(signer))
        return fksign.sign_paths([str(p) for p in paths], product=product, track=track, policy=POLICY,
                                 provider=signer, env={**ENV, **(env or {})}, state=self.state,
                                 sleep=lambda s: None, **kw)  # fmt: skip


class Discovery(Case):
    def test_by_content_not_by_name(self):
        stage = self.bundle()
        with zipfile.ZipFile(stage / "extra.zip", "w") as archive:
            archive.writestr("x.exe", "MZ not really")
        (stage / "fake.dll").write_text("just text")
        make_pe(stage / "helper.dll")
        names = [p.name for p in fksign.discover([str(stage)])]
        self.assertEqual(sorted(names), ["FK Rig.exe", "FK Rig.vst3", "helper.dll"])

    def test_vst3_bundle_signs_the_binary_not_the_folder(self):
        stage = self.bundle()
        found = fksign.discover([str(stage / "FK Rig.vst3")])
        self.assertEqual([p.parent.name for p in found], ["x86_64-win"])

    def test_missing_path_is_an_error(self):
        with self.assertRaises(fksign.SignError):
            fksign.discover([str(self.tmp / "nichts")])

    def test_msi_and_zip(self):
        msi = self.tmp / "setup.msi"
        msi.write_bytes(b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1" + b"\0" * 600)
        archive = self.tmp / "portable.zip"
        with zipfile.ZipFile(archive, "w") as z:
            z.writestr("a.txt", "a")
        self.assertEqual(fksign.file_kind(msi), "msi")
        self.assertEqual(fksign.file_kind(archive), "")


class Policy(unittest.TestCase):
    def test_tracks(self):
        self.assertEqual(fksign.decide(POLICY, "fk-rig", "dev", {}), ("off", False))
        self.assertEqual(fksign.decide(POLICY, "fk-rig", "internal", {}), ("optional", False))
        for track in ("alpha", "beta", "stable"):
            self.assertEqual(fksign.decide(POLICY, "fk-rig", track, {}), ("required", True))

    def test_product_rules(self):
        self.assertEqual(fksign.decide(POLICY, "fk-off", "stable", {}), ("off", False))
        self.assertEqual(fksign.decide(POLICY, "fk-loose", "beta", {}), ("optional", False))
        self.assertEqual(fksign.decide(POLICY, "fk-loose", "stable", {}), ("required", True))

    def test_rollout_switch(self):
        rollout = {**POLICY, "enforce": False}
        self.assertEqual(fksign.decide(rollout, "fk-rig", "stable", {}), ("required", False))
        self.assertEqual(fksign.decide(rollout, "fk-rig", "stable", {"FK_SIGN_ENFORCE": "1"}), ("required", True))
        self.assertEqual(fksign.decide(POLICY, "fk-rig", "stable", {"FK_SIGN_ENFORCE": "0"}), ("required", False))
        self.assertEqual(fksign.decide(POLICY, "fk-rig", "stable", {"FK_SIGN_MODE": "off"}), ("off", False))
        with self.assertRaises(fksign.SignError):
            fksign.decide(POLICY, "fk-rig", "stable", {"FK_SIGN_MODE": "vielleicht"})

    def test_shipped_policy_is_rollout_and_covers_public_tracks(self):
        policy = fksign.load_policy()
        self.assertFalse(policy["enforce"])
        self.assertEqual(fksign.decide(policy, "x", "dev", {})[0], "off")
        for track in ("alpha", "beta", "early-access", "stable", "hotfix"):
            self.assertEqual(fksign.decide(policy, "x", track, {})[0], "required")


class Signing(Case):
    def test_success(self):
        signer = FakeSigner()
        ok, records = self.sign([self.bundle()], signer)
        self.assertTrue(ok)
        self.assertEqual(signer.calls, [["FK Rig.exe", "FK Rig.vst3"]])  # one call for all files
        self.assertEqual({r["action"] for r in records}, {"signed"})
        self.assertTrue(all(len(r["sha256"]) == 64 for r in records))

    def test_failure_blocks_when_required(self):
        signer = FakeSigner(fail=[fksign.SignError("kaputt")])
        ok, records = self.sign([self.bundle()], signer)
        self.assertFalse(ok)
        self.assertEqual({r["action"] for r in records}, {"failed"})
        self.assertIn("kaputt", records[0]["error"])

    def test_failure_does_not_block_during_rollout_or_optional(self):
        for env, track in (({"FK_SIGN_ENFORCE": "0"}, "stable"), ({}, "internal")):
            signer = FakeSigner(fail=[fksign.SignError("kaputt")])
            ok, records = self.sign([self.bundle()], signer, track=track, env=env)
            self.assertTrue(ok)
            self.assertEqual({r["action"] for r in records}, {"failed"})

    def test_missing_permission_is_not_retried(self):
        denied = fksign.classify("Status: 403 (Forbidden)\nError code: 0x80004005")
        self.assertFalse(denied.transient)
        self.assertIn("Berechtigung", str(denied))
        signer = FakeSigner(fail=[denied])
        ok, _ = self.sign([self.bundle()], signer)
        self.assertFalse(ok)
        self.assertEqual(len(signer.calls), 1)

    def test_service_unreachable_is_retried_then_fails(self):
        down = fksign.classify("SignTool Error: connection timed out")
        self.assertTrue(down.transient)
        signer = FakeSigner(fail=[down, down, down])
        ok, _ = self.sign([self.bundle()], signer)
        self.assertFalse(ok)
        self.assertEqual(len(signer.calls), 3)

    def test_retry_succeeds(self):
        signer = FakeSigner(fail=[fksign.classify("503 Service Unavailable")])
        ok, records = self.sign([self.bundle()], signer)
        self.assertTrue(ok)
        self.assertEqual(len(signer.calls), 2)
        self.assertEqual({r["action"] for r in records}, {"signed"})

    def test_timestamp_missing_is_a_failure(self):
        self.assertTrue(fksign.classify("The specified timestamp server either could not be reached").transient)
        signer = FakeSigner()
        ok, records = self.sign([self.bundle()], signer, verify=fake_verify(signer, stamp=False))
        self.assertFalse(ok)
        self.assertIn("Zeitstempel", records[0]["error"])

    def test_invalid_signature_after_signing(self):
        signer = FakeSigner()
        ok, records = self.sign([self.bundle()], signer, verify=fake_verify(signer, broken={"FK Rig.exe"}))
        self.assertFalse(ok)
        self.assertEqual({r["file"]: r["action"] for r in records}, {"FK Rig.exe": "failed", "FK Rig.vst3": "signed"})

    def test_wrong_publisher_is_a_failure(self):
        signer = FakeSigner()
        ok, records = self.sign([self.bundle()], signer, verify=fake_verify(signer, subject="CN=Fremd"))
        self.assertFalse(ok)
        self.assertIn("erwartet", records[0]["error"])

    def test_file_the_service_left_unsigned(self):
        signer = FakeSigner(skip={"FK Rig.vst3"})
        ok, records = self.sign([self.bundle()], signer)
        self.assertFalse(ok)
        self.assertEqual([r["file"] for r in records if r["action"] == "failed"], ["FK Rig.vst3"])

    def test_already_signed_and_third_party_are_left_alone(self):
        stage = self.bundle()
        make_pe(stage / "vendor.dll", b"v")
        signer = FakeSigner()
        signer.signed.add(str((stage / "FK Rig.exe").resolve()))
        before = fksign.sha256(stage / "vendor.dll")
        ok, records = self.sign([stage], signer, verify=fake_verify(signer, others={"vendor.dll"}))
        self.assertTrue(ok)
        self.assertEqual(signer.calls, [["FK Rig.vst3"]])
        actions = {r["file"]: r["action"] for r in records}
        self.assertEqual(actions, {"FK Rig.exe": "already-signed", "FK Rig.vst3": "signed", "vendor.dll": "third-party"})
        self.assertEqual(fksign.sha256(stage / "vendor.dll"), before)

    def test_repeat_signs_nothing_twice(self):
        signer, stage = FakeSigner(), self.bundle()
        self.sign([stage], signer)
        ok, records = self.sign([stage], signer)
        self.assertTrue(ok)
        self.assertEqual(len(signer.calls), 1)
        self.assertEqual({r["action"] for r in records}, {"already-signed"})

    def test_not_set_up(self):
        signer = FakeSigner(ready=False)
        ok, records = self.sign([self.bundle()], signer)
        self.assertFalse(ok)  # required and enforced
        self.assertEqual(signer.calls, [])
        ok, _ = self.sign([self.bundle()], signer, env={"FK_SIGN_ENFORCE": "0"})
        self.assertTrue(ok)  # rollout: releases of before keep working

    def test_off_touches_nothing(self):
        signer = FakeSigner()
        ok, records = self.sign([self.bundle()], signer, track="dev")
        self.assertEqual((ok, records, signer.calls), (True, [], []))

    def test_two_products_at_once_do_not_wait_for_each_other(self):
        signer, results = FakeSigner(), {}

        def one(product, folder):
            make_pe(self.tmp / folder / "a.exe", product.encode())
            results[product] = self.sign([self.tmp / folder], signer, product=product)[0]

        threads = [threading.Thread(target=one, args=(p, p)) for p in ("fk-rig", "fk-grand")]
        [t.start() for t in threads]
        [t.join(30) for t in threads]
        self.assertEqual(results, {"fk-rig": True, "fk-grand": True})

    def test_same_product_twice_waits(self):
        folder = fksign.state_dir("fk-rig", self.state)
        with fksign.Lock(folder):
            with self.assertRaises(fksign.SignError):
                fksign.Lock(folder, wait=0).__enter__()
        fksign.Lock(folder, wait=0).__enter__()  # free again after the first run

    def test_publisher_with_umlaut(self):
        self.assertEqual(fksign.unescape("CN=FK-TEST UG (haftungsbeschr\\xC3\\xA4nkt), O=x"),
                         f"CN={UMLAUT}, O=x")  # fmt: skip
        self.assertTrue(fksign.same_name("FK-Test UG (haftungsbeschra\u0308nkt)", UMLAUT))
        self.assertFalse(fksign.same_name("FK-TEST UG", UMLAUT))
        result = {"state": "valid", "subject": f'CN="{UMLAUT}", O="{UMLAUT}", C=DE'}
        self.assertTrue(fksign.is_ours(result, UMLAUT))
        self.assertEqual(fksign.common_name("/C=DE/O=x/CN=" + UMLAUT), UMLAUT)

    def test_no_secret_in_output(self):
        os.environ["AZURE_CLIENT_SECRET"] = "s3cr3t-value"
        self.addCleanup(os.environ.pop, "AZURE_CLIENT_SECRET")
        text = fksign.scrub("token eyJhbGciOiJSUzI1NiJ9.eyJhdWQiOiJodHRwczovL2NvZGVzaWduaW5n.abc s3cr3t-value")
        self.assertNotIn("s3cr3t", text)
        self.assertNotIn("eyJ", text)


class FinalReport(Case):
    def packages(self, signer):
        stage = self.bundle()
        self.sign([stage], signer)
        out = self.tmp / "out"
        out.mkdir()
        archive = out / "FK-Rig-1.2.0-windows-x64-portable.zip"
        with zipfile.ZipFile(archive, "w") as z:
            for path in stage.rglob("*"):
                if path.is_file():
                    z.write(path, path.relative_to(stage.parent))
        setup = make_pe(out / "FK-Rig-1.2.0-windows-x64-setup.exe", b"s")
        return out, archive, setup

    def report(self, files, signer, verify, track="stable", env=None):
        return fksign.final_report([str(f) for f in files], product="fk-rig", track=track, version="1.2.0",
                                   out=str(self.tmp / "out"), policy=POLICY, env={**ENV, **(env or {})},
                                   state=self.state, verify=verify, provider=signer)  # fmt: skip

    def zip_aware(self, signer, signed_names):
        """Files inside the zip are extracted under other paths: verify by content."""
        hashes = {fksign.sha256(Path(p)) for p in signer.signed}

        def verify(path):
            if fksign.sha256(path) in hashes or path.name in signed_names:
                return {"state": "valid", "subject": "CN=FK Test", "issuer": "", "thumbprint": "",
                        "timestamped": True, "timestamp": "Dec 27 10:00:00 2026 GMT", "detail": ""}
            return {"state": "unsigned", "subject": "", "issuer": "", "thumbprint": "",
                    "timestamped": False, "timestamp": "", "detail": ""}

        return verify

    def test_signed_release(self):
        signer = FakeSigner()
        out, archive, setup = self.packages(signer)
        self.sign([setup], signer)
        ok, report = self.report([archive, setup], signer, self.zip_aware(signer, {setup.name}))
        self.assertTrue(ok)
        self.assertEqual(report["result"], "signed")
        self.assertEqual(report["signatures_used"], 3)
        self.assertEqual([p["state"] for p in report["packages"]], ["signed", "signed"])
        self.assertEqual(report["packages"][0]["checked"], 2)  # exe and vst3 inside the zip
        self.assertEqual(report["packages"][0]["sha256"], fksign.sha256(archive))
        written = json.loads((out / "fk-rig-1.2.0-windows.signing.json").read_text())
        self.assertEqual(written["report"], fksign.REPORT_FORMAT)
        self.assertNotIn("path", written["files"][0])

    def test_unsigned_installer_blocks_the_release(self):
        signer = FakeSigner()
        out, archive, setup = self.packages(signer)
        ok, report = self.report([archive, setup], signer, self.zip_aware(signer, set()))
        self.assertFalse(ok)
        self.assertEqual(report["result"], "failed")
        self.assertTrue(any(setup.name in e for e in report["errors"]))

    def test_rollout_reports_unsigned_but_goes_on(self):
        signer = FakeSigner(ready=False)
        out, archive, setup = self.packages(signer)
        ok, report = self.report([archive, setup], signer, self.zip_aware(signer, set()),
                                 env={"FK_SIGN_ENFORCE": "0"})  # fmt: skip
        self.assertTrue(ok)
        self.assertEqual(report["result"], "unsigned")

    def test_interrupted_run_can_be_repeated(self):
        """Signing stopped after the stage; the second run finishes without signing twice."""
        signer = FakeSigner()
        out, archive, setup = self.packages(signer)  # run 1 ends here (no installer signature)
        self.sign([self.tmp / "stage" / "FK Rig"], signer)  # run 2 starts over
        self.sign([setup], signer)
        ok, report = self.report([archive, setup], signer, self.zip_aware(signer, {setup.name}))
        self.assertTrue(ok)
        self.assertEqual(report["signatures_used"], 3)

    def test_linux_files_are_not_touched(self):
        signer = FakeSigner()
        out = self.tmp / "out"
        out.mkdir()
        tar = out / "FK-Rig-1.2.0-linux-x64-vst3.tar.gz"
        tar.write_bytes(b"\x1f\x8b" + b"\0" * 100)
        appimage = out / "FK-Rig-1.2.0-linux-x64.AppImage"
        appimage.write_bytes(b"\x7fELF" + b"\0" * 100)
        before = (fksign.sha256(tar), fksign.sha256(appimage))
        self.assertEqual(fksign.discover([str(out)]), [])
        ok, records = self.sign([out], signer)
        self.assertEqual((ok, records, signer.calls), (True, [], []))
        self.assertEqual((fksign.sha256(tar), fksign.sha256(appimage)), before)
        _, report = self.report([tar, appimage], signer, fake_verify(signer))
        self.assertEqual({p["state"] for p in report["packages"]}, {"not-applicable"})


OSSL = shutil.which(os.environ.get("FK_SIGN_OSSLSIGNCODE", "osslsigncode"))


@unittest.skipUnless(OSSL and shutil.which("openssl") and os.name != "nt", "osslsigncode/openssl fehlen")
class RealSignature(Case):
    """Real Authenticode signatures with a certificate made for this test."""

    def setUp(self):
        super().setUp()
        key, cert, self.p12 = self.tmp / "k.pem", self.tmp / "c.pem", self.tmp / "c.p12"
        subprocess.run(["openssl", "req", "-x509", "-utf8", "-newkey", "rsa:2048", "-nodes", "-keyout", str(key),
                        "-out", str(cert), "-days", "2", "-subj", f"/CN={UMLAUT}/O={UMLAUT}",
                        "-addext", "extendedKeyUsage=codeSigning"], check=True, capture_output=True)  # fmt: skip
        subprocess.run(["openssl", "pkcs12", "-export", "-inkey", str(key), "-in", str(cert),
                        "-out", str(self.p12), "-passout", "pass:test"], check=True, capture_output=True)  # fmt: skip
        self.env = {"FK_SIGN_PUBLISHER": UMLAUT, "FK_SIGN_PROVIDER": "pkcs12", "FK_SIGN_PKCS12": str(self.p12),
                    "FK_SIGN_PKCS12_PASSWORD": "test", "FK_SIGN_CAFILE": str(cert),
                    "FK_SIGN_OSSLSIGNCODE": OSSL, "FK_SIGN_TIMESTAMP_URL": "",
                    "FK_SIGN_REQUIRE_TIMESTAMP": "0"}  # fmt: skip

    def run_sign(self, paths):
        return fksign.sign_paths([str(p) for p in paths], product="fk-rig", track="stable", policy=POLICY,
                                 provider=fksign.provider_from(self.env), env=self.env, state=self.state,
                                 verify=lambda p: fksign.verify_file(p, self.env))  # fmt: skip

    def test_sign_verify_tamper(self):
        stage = self.bundle()
        ok, records = self.run_sign([stage])
        self.assertTrue(ok, records)
        self.assertEqual({r["action"] for r in records}, {"signed"})
        exe = stage / "FK Rig.exe"
        self.assertTrue(fksign.has_signature(exe))
        result = fksign.verify_file(exe, self.env)
        self.assertEqual((result["state"], fksign.common_name(result["subject"])), ("valid", UMLAUT))
        # Repeat: nothing is signed again.
        _, again = self.run_sign([stage])
        self.assertEqual({r["action"] for r in again}, {"already-signed"})
        # One changed byte in the code: the signature no longer holds.
        data = bytearray(exe.read_bytes())
        data[520] ^= 0xFF
        exe.write_bytes(bytes(data))
        self.assertEqual(fksign.verify_file(exe, self.env)["state"], "invalid")


if __name__ == "__main__":
    unittest.main()
