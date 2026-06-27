import os

deb_script_path = "/home/randy/Workspace/REPOS/nikos/packaging/deb/build.sh"
if os.path.exists(deb_script_path):
    with open(deb_script_path, 'r') as f:
        content = f.read()
    
    content = content.replace('VERSION="1.0.0"', 'VERSION="${1:-1.0.0}"\nVERSION="${VERSION#v}"')
    
    with open(deb_script_path, 'w') as f:
        f.write(content)
    print(f"Updated {deb_script_path}")

ci_path = "/home/randy/Workspace/REPOS/nikos/.github/workflows/build-linux.yml"
if os.path.exists(ci_path):
    with open(ci_path, 'r') as f:
        content = f.read()

    release_job = """
  release:
    needs: build-linux
    if: startsWith(github.ref, 'refs/tags/v')
    runs-on: ubuntu-24.04
    steps:
      - name: Checkout Code
        uses: actions/checkout@v4

      - name: Install Packaging Dependencies
        run: |
          sudo apt-get update
          sudo apt-get install -y dpkg-dev cmake

      - name: Build Debian Package
        run: |
          export VERSION="${GITHUB_REF_NAME}"
          bash packaging/deb/build.sh "$VERSION"

      - name: Publish GitHub Release
        uses: softprops/action-gh-release@v2
        with:
          files: packaging/*.deb
        env:
          GITHUB_TOKEN: ${{ secrets.GITHUB_TOKEN }}
"""

    if "release:" not in content:
        with open(ci_path, 'a') as f:
            f.write("\n" + release_job)
        print("Added release job to nikos build-linux.yml")
