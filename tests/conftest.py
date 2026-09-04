"""Make the python/ reference modules importable from the tests."""

import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_PY = os.path.join(os.path.dirname(_HERE), "python")
if _PY not in sys.path:
    sys.path.insert(0, _PY)
