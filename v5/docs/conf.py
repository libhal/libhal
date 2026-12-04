# Copyright 2026 Khalil Estell and the libhal contributors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""The v5 module reference; theme assets are shared with the stable docs."""

from pathlib import Path
import json
import os

project = "libhal"
API_VERSION = os.environ.get("LIBHAL_API_VERSION", "local")
LOCAL_BUILD = os.environ.get("LIBHAL_LOCAL_BUILD")
shared_docs = Path(__file__).resolve().parents[2] / "v4/docs"
extensions = ["breathe", "myst_parser"]
breathe_projects = {project: "build/xml"}
breathe_default_project = project
breathe_default_members = ("members",)
breathe_domain_by_extension = {"cppm": "cpp"}
source_suffix = {".rst": "restructuredtext", ".md": "markdown"}
master_doc = "index"
exclude_patterns = ["build", ".venv"]
highlight_language = "c++"
html_theme = "pydata_sphinx_theme"
html_theme_options = {
    "navbar_start": ["navbar-logo", "guide_links", "version-switcher"],
    "navbar_center": ["navbar-nav"],
    "navbar_end": ["navbar-icon-links"],
    "navbar_persistent": ["search-button-field", "theme-switcher"],
    "switcher": {
        "json_url": "switcher.json" if LOCAL_BUILD else
                    f"https://libhal.github.io/api/{project}/switcher.json",
        "version_match": API_VERSION,
    },
    "check_switcher": False,
}
html_static_path = [str(shared_docs / "_static")]
templates_path = [str(shared_docs / "_templates")]
html_favicon = str(shared_docs / "_static/favicon.ico")
html_logo = str(shared_docs / "_static/logo.png")
html_css_files = ["extra.css"]


def write_local_switcher(app, exception):
    if LOCAL_BUILD and exception is None:
        (Path(app.outdir) / "switcher.json").write_text(
            json.dumps([{"version": API_VERSION, "url": "."}]))


def setup(app):
    app.connect("build-finished", write_local_switcher)
