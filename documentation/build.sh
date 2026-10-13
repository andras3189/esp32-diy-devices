#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

echo "=== Building English documentation (site/en/) ==="
mkdocs build -f mkdocs.en.yml --strict

echo "=== Building Hungarian documentation (site/hu/) ==="
mkdocs build -f mkdocs.hu.yml --strict

echo "=== Creating root redirect (site/index.html -> en/) ==="
cat << 'EOF' > site/index.html
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta http-equiv="refresh" content="0; url=en/">
  <link rel="canonical" href="en/">
  <title>Redirecting to English Documentation</title>
  <script>
    window.location.replace("en/");
  </script>
</head>
<body>
  <p>Redirecting to <a href="en/">English documentation</a>...</p>
</body>
</html>
EOF

echo "=== Documentation successfully built in $SCRIPT_DIR/site ==="
