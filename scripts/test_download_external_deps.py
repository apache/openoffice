# Licensed to the Apache Software Foundation (ASF) under one
# or more contributor license agreements.  See the NOTICE file
# distributed with this work for additional information
# regarding copyright ownership.  The ASF licenses this file
# to you under the Apache License, Version 2.0 (the
# "License"); you may not use this file except in compliance
# with the License.  You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing,
# software distributed under the License is distributed on an
# "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
# KIND, either express or implied.  See the License for the
# specific language governing permissions and limitations
# under the License.

"""End-to-end tests for SHA512/SHA256/SHA1/MD5 support in download_external_dependencies.pl."""

import functools
import hashlib
import http.server
import os
import subprocess
import tempfile
import threading
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "main" / "solenv" / "bin" / "download_external_dependencies.pl"


def _has_lwp() -> bool:
    res = subprocess.run(
        ["perl", "-MLWP::UserAgent", "-e", "1"],
        capture_output=True,
        check=False,
    )
    return res.returncode == 0


class TestDownloadExternalDependencies(unittest.TestCase):
    def test_perl_syntax_check(self):
        if not _has_lwp():
            self.skipTest("Perl LWP::UserAgent not installed")
        res = subprocess.run(["perl", "-c", str(SCRIPT)], capture_output=True, text=True, check=False)
        self.assertEqual(res.returncode, 0, msg=res.stderr)

    def test_sha512_sha256_sha1_md5_and_tamper_rejection(self):
        if not _has_lwp():
            self.skipTest("Perl LWP::UserAgent not installed")

        with tempfile.TemporaryDirectory() as tmp:
            tmp_path = Path(tmp)
            serve_dir = tmp_path / "serve"
            target_dir = tmp_path / "ext_sources"
            serve_dir.mkdir()
            target_dir.mkdir()

            payloads = {
                "SHA512": ("pkg-sha512.tgz", b"aoo-sha512-payload", hashlib.sha512),
                "SHA256": ("pkg-sha256.tgz", b"aoo-sha256-payload", hashlib.sha256),
                "SHA1": ("pkg-sha1.tgz", b"aoo-sha1-payload", hashlib.sha1),
                "MD5": ("pkg-md5.tgz", b"aoo-md5-payload", hashlib.md5),
            }
            for _, (fname, data, _) in payloads.items():
                (serve_dir / fname).write_bytes(data)

            handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(serve_dir))

            class QuietHandler(http.server.SimpleHTTPRequestHandler):
                def log_message(self, format, *args):
                    pass

            quiet = functools.partial(QuietHandler, directory=str(serve_dir))
            server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), quiet)
            port = server.server_address[1]
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()

            try:
                blocks = []
                expected_files = []
                for alg, (fname, data, hasher) in payloads.items():
                    digest = hasher(data).hexdigest()
                    blocks.append(
                        f"if ( true )\n"
                        f"    {alg} = {digest}\n"
                        f"    name = {fname}\n"
                        f"    URL1 = http://127.0.0.1:{port}/{fname}\n"
                    )
                    expected_files.append(target_dir / f"{digest}-{fname}")

                deps_file = tmp_path / "external_deps.lst"
                deps_file.write_text("\n".join(blocks), encoding="utf-8")

                env = dict(os.environ)
                env["TARFILE_LOCATION"] = str(target_dir)

                # First run downloads and verifies all four algorithms
                res = subprocess.run(
                    ["perl", str(SCRIPT), str(deps_file)],
                    env=env,
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(res.returncode, 0, msg=res.stdout + res.stderr)
                for path in expected_files:
                    self.assertTrue(path.is_file(), f"Missing downloaded file {path}")

                # Second run verifies existing files via IsPresent()
                res2 = subprocess.run(
                    ["perl", str(SCRIPT), str(deps_file)],
                    env=env,
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(res2.returncode, 0, msg=res2.stdout + res2.stderr)
                self.assertIn("SHA256 checksum is OK", res2.stdout)
                self.assertIn("SHA512 checksum is OK", res2.stdout)

                # Bad SHA256 must fail and not leave a valid file behind
                bad_deps = tmp_path / "bad_deps.lst"
                bad_deps.write_text(
                    f"if ( true )\n"
                    f"    SHA256 = {'0' * 64}\n"
                    f"    name = pkg-sha256.tgz\n"
                    f"    URL1 = http://127.0.0.1:{port}/pkg-sha256.tgz\n",
                    encoding="utf-8",
                )
                res_bad = subprocess.run(
                    ["perl", str(SCRIPT), str(bad_deps)],
                    env=env,
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertNotEqual(res_bad.returncode, 0)
                self.assertFalse((target_dir / f"{'0' * 64}-pkg-sha256.tgz").exists())
            finally:
                server.shutdown()
                server.server_close()


if __name__ == "__main__":
    unittest.main()
