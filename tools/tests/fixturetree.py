"""What test_screenblocks.py needs of git."""

import os
import subprocess
import sys

sys.dont_write_bytecode = True
TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPOSITORY = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)

GIT_ENVIRONMENT = {"GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1", "GIT_AUTHOR_NAME": "fixture",
                   "GIT_AUTHOR_EMAIL": "fixture@example.invalid", "GIT_COMMITTER_NAME": "fixture",
                   "GIT_COMMITTER_EMAIL": "fixture@example.invalid"}


def git(root, *arguments):
    environment = dict(os.environ, **GIT_ENVIRONMENT)
    subprocess.run(["git", "-C", root] + list(arguments), check=True, capture_output=True, env=environment)
