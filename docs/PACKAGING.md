# Desktop packaging contract

Launcher resources resolve relative to the installed executable or NEBBY_APP_ROOT. Managed tools are tools/3dsrecomp/3dsrecomp and runtimes/zakuro/zakuro. Development overrides remain optional. Library/config/save/build data are separate from bundled tools.

scripts/stage-desktop.sh creates a NEW staging directory and refuses overwrites. It stages the actual local launcher and both tools, title metadata and license notices. scripts/LaunchNebby.sh sets relative resource/data/workspace paths. It deliberately copies no retail dump, saves, console identity, generated C, game archive or game executable.

This is not yet a complete public release recipe: native SDK/runtime sources and frontend dependency libraries must be exported with complete corresponding donor sources and notices, then verified by importing and compiling a user's own Moon dump into the staged workspace. The current working development runtime must not be replaced to conceal missing packaged SDK pieces.

Do not publish local managed binaries until component provenance/license notices are resolved (especially missing upstream 3dsrecomp license text). Source-only audit success is not a binary release license/dependency audit. Experimental retail runtime testing remains dependent on a user-supplied experimental title; fabricated import fixtures cannot prove gameplay compatibility.
