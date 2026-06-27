import os

ci_path = "/home/randy/Workspace/REPOS/nikos/.github/workflows/build-linux.yml"
with open(ci_path, 'r') as f:
    content = f.read()

# Strip out the release job
if "  release:" in content:
    content = content.split("  release:")[0]

packaging_steps = """
      - name: Install Packaging Dependencies
        if: startsWith(github.ref, 'refs/tags/v')
        run: |
          sudo apt-get install -y dpkg-dev

      - name: Build Debian Package
        if: startsWith(github.ref, 'refs/tags/v')
        run: |
          export VERSION="${GITHUB_REF_NAME}"
          bash packaging/deb/build.sh "$VERSION"

      - name: Publish GitHub Release
        uses: softprops/action-gh-release@v2
        if: startsWith(github.ref, 'refs/tags/v')
        with:
          files: packaging/*.deb
        env:
          GITHUB_TOKEN: ${{ secrets.GITHUB_TOKEN }}
"""

if "Build Debian Package" not in content:
    content += packaging_steps
    with open(ci_path, 'w') as f:
        f.write(content)
    print("Fixed nikos build-linux.yml")
