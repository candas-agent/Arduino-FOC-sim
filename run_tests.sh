#!/bin/sh
# Run the SimpleFOC simulation suite: ./run_tests.sh [options]   (./run_tests.sh --help for the options)
# Needs: g++ (C++17), git, python3 with PyYAML (matplotlib for the plots): pip install -r requirements.txt
python3 -c "import yaml" 2>/dev/null || { echo "Python packages are missing: pip install -r requirements.txt (docs/getting-started.md)" >&2; exit 2; }
exec python3 "$(dirname "$0")/suite/run_suite.py" "$@"
