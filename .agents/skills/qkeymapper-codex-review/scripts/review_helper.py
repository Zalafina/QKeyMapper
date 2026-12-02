#!/usr/bin/env python3
"""Helper CLI for QKeyMapper local Gemini <-> Codex commit review workflows.

Strict non-elevated utility using Python standard library only. Never executes
git commit, git push, index-mutating optional locks, or elevated uac/gsudo commands.
All generated and checked review workspace artifacts live inside the repository root.
"""

from __future__ import annotations

import argparse
from datetime import datetime
import json
import os
from pathlib import Path, PureWindowsPath
import posixpath
import re
import stat
import subprocess
import sys
from typing import Any
import uuid


BATCH_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_.-]{0,127}$")
ROUND_FILE_RE = re.compile(
    r"^(\d{2})_(gemini|codex)_(submission|review|response|recheck)(?:_r(\d+))?\.md$"
)
FENCE_RE = re.compile(r"^\s*(`{3,}|~{3,})")
INLINE_CODE_RE = re.compile(r"`+[^`]*`+")
MD_LINK_RE = re.compile(r"\[[^\]]*\]\(([^)]*)\)")
LINE_FRAG_RE = re.compile(r"^L(\d+)(?:-L(\d+))?$")
HEX_SHA_RE = re.compile(r"^[0-9a-fA-F]{7,40}$")
HEX_RANGE_RE = re.compile(r"^`([0-9a-fA-F]{7,40})\.\.([0-9a-fA-F]{7,40})`")
WEB_SCHEME_RE = re.compile(r"^(?:https?://|mailto:)", re.IGNORECASE)
ANY_SCHEME_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")
TABLE_KV_RE = re.compile(r"^\|\s*`([a-z0-9_]+)`\s*\|\s*(.*?)\s*\|\s*$")
REMOTE_META_RE = re.compile(r"^`([^`]+)`\s*@\s*`([0-9a-fA-F]{7,40})`$")
RESP_RANGE_RE = re.compile(r"^- \*\*前置基线 → 新增本地提交\*\*：\s*(.+)$")
RESP_POST_RE = re.compile(r"^- \*\*`post_review_action`\*\*：\s*(.+)$")
RESP_CODE_HEAD_RE = re.compile(r"^- \*\*`code_head`\*\*：\s*(.+)$")
RESP_USER_DECISION_RE = re.compile(r"^- \*\*`user_decision`\*\*：\s*(.+)$")
USER_DECISIONS = ("option_a", "option_b", "option_c")
USER_DECISION_VAL_RE = re.compile(r"^`(option_a|option_b|option_c)`(?:\s*(?:$|[（(—\-:：].*))?$")
LATEST_BRANCH_REMOTE_RE = re.compile(
    r"^`([^`]+)`；远端\s+(.+?)（未纳入本批的提前提交：(.*)）$"
)
NO_DEFERRED_PREFIX_RE = re.compile(r"^无(?:$|[（(\s])")
DOC_ONLY_ANYWHERE_SUFFIXES = (".md", ".markdown", ".rst")
DOC_ONLY_ROOT_DIRS = ("docs", "readme", "handoff")
DOC_ONLY_DIR_ASSET_SUFFIXES = (
    ".md",
    ".markdown",
    ".rst",
    ".html",
    ".htm",
    ".png",
    ".jpg",
    ".jpeg",
    ".webp",
    ".gif",
    ".svg",
)

REVIEW_VERDICTS = ("PASS", "PASS_WITH_P2_P3", "CHANGES_REQUESTED", "NEEDS_USER_DECISION")
REVIEW_VERDICT_LINE_RE = re.compile(
    r"^\*\*(PASS|PASS_WITH_P2_P3|CHANGES_REQUESTED|NEEDS_USER_DECISION)(?:[。.:：!！])?\*\*(?:$|\s|[。.:：!！，,])"
)
SOFT_REVIEW_ROUND_BUDGET = 3
REWORK_ESCALATION_ROUND_LIMIT = 5
LATEST_STATUS_RE = re.compile(r"^\*\*([A-Z0-9_]+)\*\*(?:$|\s|[（(。.:：，,])")
BACKTICK_RANGE_RE = re.compile(r"`([0-9a-fA-F]{7,40})\.\.([0-9a-fA-F]{7,40})`")
DRIFT_HEAD_RANGE_RE = re.compile(r"`[^`\s]*\.\.HEAD`")
WAITING_RECHECK_RE = re.compile(r"^WAITING_R(\d+)_RECHECK$")

FILE_ATTRIBUTE_REPARSE_POINT = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)

POST_ACTIONS = ("pause_for_user", "fix_only_then_pause", "continue_after_pass")
PROFILES = ("general", "handoff-plan")
REQUIRED_SUBMISSION_KEYS = (
    "branch",
    "remote_tracking",
    "deferred_commits",
    "review_range",
    "code_head",
    "doc_head",
    "post_review_action",
    "review_profile",
)


class HelperError(Exception):
    """Domain error with a concise user-facing message."""


def is_reparse_or_symlink(st: os.stat_result) -> bool:
    """Return True if lstat result represents a symlink or Windows reparse point."""
    attrs = getattr(st, "st_file_attributes", 0)
    return bool(stat.S_ISLNK(st.st_mode) or (attrs & FILE_ATTRIBUTE_REPARSE_POINT))


def find_repo_root(start: Path | None = None) -> Path:
    """Resolve the repository root containing .git from CWD or explicit start."""
    cur = (start or Path.cwd()).resolve()
    for candidate in (cur, *cur.parents):
        if (candidate / ".git").exists():
            return candidate
    raise HelperError(f"Could not locate Git repository root from {cur}")


def ensure_within_resolved(base_real: Path, target: Path) -> Path:
    """Verify target.resolve() stays within already-resolved base directory."""
    target_real = target.resolve()
    try:
        target_real.relative_to(base_real)
    except ValueError as exc:
        raise HelperError(f"Refusing path outside {base_real}: {target_real}") from exc
    return target_real


def validate_safe_rel_part(part: str) -> None:
    """Reject traversal, separators, drive prefixes, colons, or NUL in single segment."""
    if not part or part in (".", "..") or "/" in part or "\\" in part or "\x00" in part or ":" in part:
        raise HelperError(f"Unsafe path segment rejected: {part!r}")
    win_part = PureWindowsPath(part)
    if win_part.drive or win_part.is_absolute():
        raise HelperError(f"Unsafe Windows drive/rooted segment rejected: {part!r}")


def probe_safe_dir_chain(repo_root: Path, rel_parts: tuple[str, ...]) -> Path | None:
    """Stepwise read-only directory probe: return None if missing, raise on reparse/non-dir."""
    root_real = repo_root.resolve()
    if not repo_root.is_dir():
        raise HelperError(f"Repository root is not a directory: {repo_root}")
    cur = repo_root
    for part in rel_parts:
        validate_safe_rel_part(part)
        cur = cur / part
        try:
            st = os.lstat(cur)
        except FileNotFoundError:
            return None
        except OSError as exc:
            raise HelperError(f"Cannot inspect directory {cur}: {exc}") from exc
        if is_reparse_or_symlink(st):
            raise HelperError(f"Refusing symlink or reparse directory: {cur}")
        if not stat.S_ISDIR(st.st_mode):
            raise HelperError(f"Expected directory, found non-directory: {cur}")
    ensure_within_resolved(root_real, cur)
    return cur


def validate_safe_dir_chain(
    repo_root: Path, rel_parts: tuple[str, ...], *, create_missing: bool = False
) -> Path:
    """Walk each segment from repo_root verifying real non-reparse directories."""
    root_real = repo_root.resolve()
    if not repo_root.is_dir():
        raise HelperError(f"Repository root is not a directory: {repo_root}")
    cur = repo_root
    for part in rel_parts:
        validate_safe_rel_part(part)
        cur = cur / part
        try:
            st = os.lstat(cur)
        except FileNotFoundError as exc:
            if not create_missing:
                raise HelperError(f"Missing required directory: {cur}") from exc
            cur.mkdir(exist_ok=False)
            st = os.lstat(cur)
        except OSError as exc:
            raise HelperError(f"Cannot inspect directory {cur}: {exc}") from exc
        if is_reparse_or_symlink(st):
            raise HelperError(f"Refusing symlink or reparse directory: {cur}")
        if not stat.S_ISDIR(st.st_mode):
            raise HelperError(f"Expected directory, found non-directory: {cur}")
    ensure_within_resolved(root_real, cur)
    return cur


def validate_safe_existing_file(
    repo_root: Path,
    rel_parts: tuple[str, ...],
    *,
    reject_hardlinks: bool = True,
) -> Path:
    """Verify parent dir chain and target regular file with no symlink/reparse/hardlink."""
    if not rel_parts:
        raise HelperError("Empty file path.")
    parent = validate_safe_dir_chain(repo_root, rel_parts[:-1], create_missing=False)
    validate_safe_rel_part(rel_parts[-1])
    target = parent / rel_parts[-1]
    try:
        st = os.lstat(target)
    except FileNotFoundError as exc:
        raise HelperError(f"Missing target file: {target}") from exc
    except OSError as exc:
        raise HelperError(f"Cannot inspect target file {target}: {exc}") from exc
    if is_reparse_or_symlink(st):
        raise HelperError(f"Refusing symlink or reparse file: {target}")
    if not stat.S_ISREG(st.st_mode):
        raise HelperError(f"Refusing non-regular file: {target}")
    if reject_hardlinks and st.st_nlink > 1:
        raise HelperError(f"Refusing hard-linked file (st_nlink={st.st_nlink}): {target}")
    ensure_within_resolved(repo_root.resolve(), target)
    return target


def validate_batch_name(batch: str) -> str:
    """Validate batch directory name as a single safe path segment."""
    if not BATCH_RE.fullmatch(batch) or ".." in batch:
        raise HelperError(
            "Invalid --batch name. Use a single folder name like 20261127_slice_name "
            "matching ^[A-Za-z0-9][A-Za-z0-9_.-]{0,127}$ without '..'."
        )
    return batch


def run_git(repo_root: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
    """Run a read-only git command without updating optional index stat locks."""
    proc = subprocess.run(
        ["git", "--no-optional-locks", *args],
        cwd=str(repo_root),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if check and proc.returncode != 0:
        msg = proc.stderr.strip() or proc.stdout.strip() or f"exit {proc.returncode}"
        raise HelperError(f"git {' '.join(args)} failed: {msg}")
    return proc


def run_git_bytes(repo_root: Path, *args: str) -> bytes:
    """Run a read-only git command returning raw stdout bytes without C-quoting."""
    proc = subprocess.run(
        ["git", "--no-optional-locks", *args],
        cwd=str(repo_root),
        capture_output=True,
    )
    if proc.returncode != 0:
        err = proc.stderr.decode("utf-8", errors="replace").strip()
        raise HelperError(f"git {' '.join(args)} failed: {err or proc.returncode}")
    return proc.stdout


def resolve_commit(repo_root: Path, ref: str) -> tuple[str, str]:
    """Resolve commit ref to (full_sha, short8_sha)."""
    full = run_git(repo_root, "rev-parse", "--verify", f"{ref}^{{commit}}").stdout.strip()
    return full, full[:8]


def git_ancestor(repo_root: Path, ancestor_sha: str, descendant_sha: str) -> bool:
    """Return True if ancestor_sha is an ancestor of descendant_sha."""
    proc = run_git(
        repo_root,
        "merge-base",
        "--is-ancestor",
        ancestor_sha,
        descendant_sha,
        check=False,
    )
    return proc.returncode == 0


def current_branch(repo_root: Path) -> str:
    """Return current branch name or DETACHED."""
    proc = run_git(repo_root, "symbolic-ref", "--short", "HEAD", check=False)
    if proc.returncode == 0 and proc.stdout.strip():
        return proc.stdout.strip()
    return "DETACHED"


def upstream_info(repo_root: Path) -> tuple[str | None, str | None]:
    """Return (upstream_name, upstream_full_sha) if configured, else (None, None)."""
    proc = run_git(
        repo_root, "rev-parse", "--abbrev-ref", "--symbolic-full-name", "@{upstream}", check=False
    )
    if proc.returncode != 0 or not proc.stdout.strip():
        return None, None
    name = proc.stdout.strip()
    sha = run_git(repo_root, "rev-parse", "--verify", f"{name}^{{commit}}").stdout.strip()
    return name, sha


def changed_files_in_range(repo_root: Path, base_full: str, head_full: str) -> list[str]:
    """Return changed repo-relative POSIX paths using NUL-delimited git diff with --no-renames.

    Disabling rename detection ensures renames/moves out of handoff/<task>/ emit both
    the deleted source path and added destination path.
    """
    raw = run_git_bytes(
        repo_root, "diff", "--no-renames", "--name-only", "-z", f"{base_full}..{head_full}"
    )
    paths: list[str] = []
    for entry in raw.split(b"\x00"):
        if entry:
            paths.append(entry.decode("utf-8", errors="surrogateescape"))
    return paths


def touches_handoff_task_files(changed_files: list[str]) -> bool:
    """Return True if any changed file is under handoff/<task_dir>/... (excluding top README)."""
    for rel in changed_files:
        norm = rel.replace("\\", "/").lstrip("./")
        parts = [p for p in norm.split("/") if p]
        if len(parts) >= 3 and parts[0] == "handoff":
            return True
    return False


def is_doc_only_path(rel_path: str) -> bool:
    """Return True only for pure documentation files allowed in a code_head..doc_head tail."""
    norm = rel_path.replace("\\", "/").lstrip("./")
    parts = [p for p in norm.split("/") if p]
    if not parts:
        return False
    suffix = Path(parts[-1]).suffix.lower()
    if suffix in DOC_ONLY_ANYWHERE_SUFFIXES:
        return True
    if parts[0].lower() in DOC_ONLY_ROOT_DIRS and suffix in DOC_ONLY_DIR_ASSET_SUFFIXES:
        return True
    return False


def check_doc_only_tail(
    repo_root: Path,
    code_full: str,
    code_short: str,
    doc_full: str,
    doc_short: str,
) -> str | None:
    """Verify code_head..doc_head contains only pure documentation changes."""
    if code_full == doc_full:
        return None
    tail_files = changed_files_in_range(repo_root, code_full, doc_full)
    non_doc = [p for p in tail_files if not is_doc_only_path(p)]
    if non_doc:
        preview = ", ".join(non_doc[:5])
        extra = f" (+{len(non_doc) - 5} more)" if len(non_doc) > 5 else ""
        return (
            f"code_head..doc_head ({code_short}..{doc_short}) must contain pure documentation changes only; "
            f"found non-doc file(s): {preview}{extra}."
        )
    return None


def validate_deferred_field(
    repo_root: Path,
    raw_val: str,
    expected_up_full: str | None,
    expected_up_short: str | None,
    base_full: str,
    base_short: str,
    has_upstream: bool,
    context: str,
) -> list[str]:
    """Deterministically parse and validate a deferred_commits field against Git endpoints."""
    raw = raw_val.strip()
    if not has_upstream or expected_up_full is None or expected_up_short is None:
        if not raw.startswith("无远端跟踪分支") or BACKTICK_RANGE_RE.search(raw):
            return [
                f"{context}: repository has no upstream branch; expected '无远端跟踪分支' without commit ranges (got {raw!r})."
            ]
        return []
    if expected_up_full == base_full:
        if not NO_DEFERRED_PREFIX_RE.match(raw) or BACKTICK_RANGE_RE.search(raw):
            return [
                f"{context}: upstream {expected_up_short} equals base {base_short}; "
                f"expected '无...' without a deferred commit range (got {raw!r})."
            ]
        return []
    range_match = HEX_RANGE_RE.match(raw)
    if not range_match:
        return [
            f"{context}: must start with fixed deferred range `{expected_up_short}..{base_short}` (got {raw!r})."
        ]
    try:
        d_start_full, d_start_short = resolve_commit(repo_root, range_match.group(1))
        d_end_full, d_end_short = resolve_commit(repo_root, range_match.group(2))
    except HelperError as exc:
        return [f"{context}: {exc}"]
    if d_start_full != expected_up_full or d_end_full != base_full:
        return [
            f"{context}: deferred range {d_start_short}..{d_end_short} does not match expected "
            f"{expected_up_short}..{base_short}."
        ]
    return []


def read_text_lf_strict(path: Path) -> tuple[str | None, list[str]]:
    """Verify UTF-8 without BOM and pure LF line endings. Returns (text, errors)."""
    try:
        raw = path.read_bytes()
    except OSError as exc:
        return None, [f"{path}: cannot read file ({exc})."]
    errs: list[str] = []
    if raw.startswith(b"\xef\xbb\xbf"):
        errs.append(f"{path}: UTF-8 BOM is forbidden; expected UTF-8 without BOM.")
    if b"\r" in raw:
        errs.append(f"{path}: CR (CRLF) detected; expected pure LF line endings.")
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        errs.append(f"{path}: invalid UTF-8 ({exc}).")
        return None, errs
    return text, errs


def normalize_lf_bytes(content: str) -> bytes:
    """Normalize line endings to LF without BOM and encode as UTF-8 bytes."""
    normalized = content.replace("\r\n", "\n").replace("\r", "\n")
    if not normalized.endswith("\n"):
        normalized += "\n"
    return normalized.encode("utf-8")


def write_exclusive_lf(path: Path, content: str) -> None:
    """Exclusively create path with O_CREAT | O_EXCL, refusing any pre-existing file/link."""
    data = normalize_lf_bytes(content)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    try:
        fd = os.open(str(path), flags, 0o644)
    except FileExistsError as exc:
        raise HelperError(f"{path} already exists; refusing exclusive creation.") from exc
    except OSError as exc:
        raise HelperError(f"Failed creating {path}: {exc}") from exc
    try:
        view = memoryview(data)
        written = 0
        while written < len(data):
            written += os.write(fd, view[written:])
        os.fsync(fd)
    finally:
        os.close(fd)


def write_atomic_lf(path: Path, content: str) -> None:
    """Atomically write UTF-8 LF text via same-directory O_EXCL temp file + os.replace."""
    data = normalize_lf_bytes(content)
    tmp_path = path.parent / f".{path.name}.{os.getpid()}.{uuid.uuid4().hex[:8]}.tmp"
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    fd = os.open(str(tmp_path), flags, 0o644)
    replaced = False
    try:
        try:
            view = memoryview(data)
            written = 0
            while written < len(data):
                written += os.write(fd, view[written:])
            os.fsync(fd)
        finally:
            os.close(fd)
        os.replace(str(tmp_path), str(path))
        replaced = True
    finally:
        if not replaced:
            try:
                tmp_path.unlink(missing_ok=True)
            except OSError:
                pass


def iter_markdown_links(text: str) -> list[tuple[int, str]]:
    """Extract (1-based line_no, raw_target) outside fenced and inline code spans."""
    results: list[tuple[int, str]] = []
    fence_char: str | None = None
    fence_len = 0
    for idx, line in enumerate(text.splitlines(), start=1):
        fence_match = FENCE_RE.match(line)
        if fence_match:
            marker = fence_match.group(1)
            if fence_char is None:
                fence_char = marker[0]
                fence_len = len(marker)
            elif marker[0] == fence_char and len(marker) >= fence_len:
                fence_char = None
                fence_len = 0
            continue
        if fence_char is not None:
            continue
        cleaned = INLINE_CODE_RE.sub("", line)
        for match in MD_LINK_RE.finditer(cleaned):
            raw_inner = match.group(1).strip()
            if not raw_inner:
                results.append((idx, ""))
                continue
            if raw_inner.startswith("<"):
                if ">" not in raw_inner:
                    results.append((idx, ""))
                    continue
                target = raw_inner[1 : raw_inner.index(">")].strip()
            else:
                tokens = raw_inner.split()
                target = tokens[0] if tokens else ""
            results.append((idx, target))
    return results


def _reject_lexical_non_repo_target(target: str) -> str | None:
    """Return error reason before touching filesystem if target is non-relative."""
    if not target:
        return "empty link target"
    if "\x00" in target:
        return f"NUL byte in link target '{target}'"
    if WEB_SCHEME_RE.match(target):
        return None
    if ANY_SCHEME_RE.match(target):
        return f"non-relative URI or drive path '{target}' is forbidden"
    rel_part, _, _ = target.partition("#")
    if not rel_part:
        return None
    if rel_part.startswith(("/", "\\")):
        return f"rooted or UNC link path '{target}' is forbidden"
    if ":" in rel_part:
        return f"drive letter or colon in link path '{target}' is forbidden"
    win_path = PureWindowsPath(rel_part)
    if win_path.drive or win_path.is_absolute():
        return f"absolute Windows link path '{target}' is forbidden"
    for seg in rel_part.replace("\\", "/").split("/"):
        if not seg or seg in (".", ".."):
            continue
        try:
            validate_safe_rel_part(seg)
        except HelperError as exc:
            return str(exc)
    return None


def check_markdown_links(repo_root: Path, md_path: Path, text: str) -> list[str]:
    """Validate relative workspace links without escaping repo_root or following reparse/hardlinks."""
    errs: list[str] = []
    repo_real = repo_root.resolve()
    try:
        md_dir_rel = md_path.parent.resolve().relative_to(repo_real).as_posix()
    except ValueError:
        return [f"{md_path}: file lies outside repository root {repo_real}."]
    if md_dir_rel == ".":
        md_dir_rel = ""

    line_count_cache: dict[Path, int] = {}
    for line_no, target in iter_markdown_links(text):
        if WEB_SCHEME_RE.match(target):
            continue
        lexical_err = _reject_lexical_non_repo_target(target)
        if lexical_err:
            errs.append(f"{md_path}:{line_no}: {lexical_err}.")
            continue

        rel_part, has_hash, fragment = target.partition("#")
        if not rel_part:
            target_file = md_path
            target_is_regular = True
        else:
            joined = f"{md_dir_rel}/{rel_part}" if md_dir_rel else rel_part
            norm_posix = posixpath.normpath(joined.replace("\\", "/"))
            if norm_posix == ".." or norm_posix.startswith("../") or posixpath.isabs(norm_posix):
                errs.append(
                    f"{md_path}:{line_no}: link target '{target}' lexically escapes repository root."
                )
                continue

            parts = [] if norm_posix == "." else [p for p in norm_posix.split("/") if p and p != "."]
            cur = repo_root
            traversal_failed = False
            target_is_regular = False
            for idx_part, part in enumerate(parts):
                try:
                    validate_safe_rel_part(part)
                except HelperError as exc:
                    errs.append(f"{md_path}:{line_no}: {exc}")
                    traversal_failed = True
                    break
                cur = cur / part
                try:
                    st = os.lstat(cur)
                except FileNotFoundError:
                    errs.append(
                        f"{md_path}:{line_no}: broken link target '{target}' (missing {cur})."
                    )
                    traversal_failed = True
                    break
                except OSError as exc:
                    errs.append(
                        f"{md_path}:{line_no}: cannot stat link target '{target}' ({exc})."
                    )
                    traversal_failed = True
                    break
                if is_reparse_or_symlink(st):
                    errs.append(
                        f"{md_path}:{line_no}: link target '{target}' traverses symlink/reparse '{cur}'."
                    )
                    traversal_failed = True
                    break
                if idx_part < len(parts) - 1:
                    if not stat.S_ISDIR(st.st_mode):
                        errs.append(
                            f"{md_path}:{line_no}: broken link target '{target}' (non-directory '{cur}')."
                        )
                        traversal_failed = True
                        break
                else:
                    if stat.S_ISREG(st.st_mode):
                        if st.st_nlink > 1:
                            errs.append(
                                f"{md_path}:{line_no}: link target '{target}' points to hard-linked file (st_nlink={st.st_nlink})."
                            )
                            traversal_failed = True
                            break
                        target_is_regular = True
                    elif not stat.S_ISDIR(st.st_mode):
                        errs.append(
                            f"{md_path}:{line_no}: link target '{target}' is neither regular file nor directory."
                        )
                        traversal_failed = True
                        break
            if traversal_failed:
                continue

            target_real = cur.resolve()
            try:
                target_real.relative_to(repo_real)
            except ValueError:
                errs.append(
                    f"{md_path}:{line_no}: resolved link target '{target}' escapes repository root."
                )
                continue
            target_file = target_real

        if has_hash and target_is_regular:
            frag_match = LINE_FRAG_RE.fullmatch(fragment)
            if frag_match:
                start_line = int(frag_match.group(1))
                end_line = int(frag_match.group(2) or start_line)
                if start_line < 1 or end_line < start_line:
                    errs.append(
                        f"{md_path}:{line_no}: invalid line range '#{fragment}' in '{target}'."
                    )
                    continue
                if target_file not in line_count_cache:
                    try:
                        total_lines = len(
                            target_file.read_text(encoding="utf-8", errors="replace").splitlines()
                        )
                    except OSError as exc:
                        errs.append(
                            f"{md_path}:{line_no}: cannot read link target {target_file}: {exc}"
                        )
                        continue
                    line_count_cache[target_file] = total_lines
                total = line_count_cache[target_file]
                if end_line > total:
                    errs.append(
                        f"{md_path}:{line_no}: line anchor '#{fragment}' exceeds "
                        f"{target_file.name} ({total} lines)."
                    )
    return errs


def classify_commit_tag(subject: str) -> str:
    """Derive a concise tag from a commit subject."""
    if ":" in subject:
        return subject.split(":", 1)[0].strip()
    return "commit"


def build_submission_markdown(
    *,
    batch: str,
    branch: str,
    upstream_name: str | None,
    upstream_short: str | None,
    deferred_note: str,
    base_short: str,
    code_short: str,
    doc_short: str,
    post_action: str,
    profile: str,
    title: str,
    commits: list[tuple[str, str]],
    diff_stat: str,
    diff_check_ok: bool,
    changed_files: list[str],
    today: str,
) -> str:
    """Render 01_gemini_submission.md using strict relative link levels."""
    remote_display = (
        f"`{upstream_name}` @ `{upstream_short}`" if upstream_name and upstream_short else "无远端跟踪分支"
    )
    commit_rows = "\n".join(
        f"| {i} | `{sha}` | `{classify_commit_tag(subj)}` | `{subj}` |"
        for i, (sha, subj) in enumerate(commits, start=1)
    )
    if profile == "handoff-plan":
        checklist_note = (
            "- 本批 `review_profile=handoff-plan`，额外核对 "
            "[mcp-handoff-checklist.md](../../../.agents/skills/qkeymapper-codex-review/references/mcp-handoff-checklist.md)。\n"
        )
    elif any(f.replace("\\", "/") == "handoff/README.md" for f in changed_files):
        checklist_note = (
            "- 本批 `review_profile=general`，未涉及 `handoff/<任务目录>/` 下的主计划、能力矩阵或验证记录"
            "（仅包含顶层导航 `handoff/README.md` 入口引用）。\n"
        )
    else:
        checklist_note = (
            "- 本批 `review_profile=general`，不涉及 `handoff/<任务目录>/` 下的主计划、能力矩阵或验证记录。\n"
        )
    return f"""# Gemini 本地提交送审单：`{batch}`（`{title}`）

| 字段 | 值 |
|---|---|
| `generated_at` | `{today}` |
| `branch` | `{branch}` |
| `remote_tracking` | {remote_display} |
| `deferred_commits` | {deferred_note} |
| `review_range` | `{base_short}..{doc_short}`（共 {len(commits)} 条本地未推送提交） |
| `code_head` | `{code_short}` |
| `doc_head` | `{doc_short}` |
| `post_review_action` | `{post_action}` |
| `review_profile` | `{profile}` |

- **现场核对**：`git status --short` 为空；`git diff --check {base_short}..{doc_short}` {"通过（退出 0）" if diff_check_ok else "存在告警（见下方）"}；本批未执行 `git push`。
- **评审约束**：请 Codex 按 [qkeymapper-codex-review SKILL](../../../.agents/skills/qkeymapper-codex-review/SKILL.md) 执行只读评审，将结论写入 `02_codex_review_r1.md`（禁止修改跟踪文件或调用 UAC/gsudo）并更新 [LATEST.md](../LATEST.md)；收口或发回时严格继承 `post_review_action={post_action}`，并将简短「回传给 Gemini 的确认提示词」同时附在评审文件第 6 节及对用户的聊天回复末尾（统一用 ```` ```text ```` 纯文本代码块包裹，严禁使用 `>` 引用块且正文不加多余 Markdown 反引号）。

---

## 1. 待审本地提交清单

| 顺序 | SHA (8位) | 范围／类型 | 提交信息 |
|---|---|---|---|
{commit_rows}

### 差异统计（`git diff --stat {base_short}..{doc_short}`）

```text
{diff_stat.rstrip()}
```

## 2. 变更摘要与重点审阅项

{checklist_note}- **本次核心目标**：TODO(Gemini): 用 1–2 句写明本批真正要交付的成果与验收初衷。
- **文件分层（`Core` / `Auxiliary`）**：
  - `Core`（核心交付物）：TODO(Gemini): 列出主源码、核心文档、配置、契约或主测试。
  - `Auxiliary`（辅助／顺带文件）：无（或列出非主链路辅助脚本／校验工具；仅安全、数据损坏或破坏仓库基线可阻断）。
- TODO(Gemini): 补充核心改动说明、边界取舍与重点核验文件路径。

## 3. 验证与原始证据索引

- TODO(Gemini): 补充实际运行的单测/构建/产品验证结果、日志路径（`../../...`）及产物 SHA256 前 8 位。

## 4. 明确未验范围

- TODO(Gemini): 如实列明未执行的验证平台、驱动或功能边界。
"""


def build_latest_markdown(
    *,
    batch: str,
    title: str,
    branch: str,
    upstream_name: str | None,
    upstream_short: str | None,
    deferred_note: str,
    base_short: str,
    code_short: str,
    doc_short: str,
    post_action: str,
    profile: str,
    status_label: str,
    status_detail: str,
    latest_author_rel: str,
    latest_codex_text: str,
    next_codex_rel: str,
    previous_closed: str,
    range_note: str = "",
    closed_codex_rel: str | None = None,
) -> str:
    """Render out/codex_review/LATEST.md pointer document."""
    remote_line = (
        f"`{upstream_name}` @ `{upstream_short}`" if upstream_name and upstream_short else "无远端跟踪分支"
    )
    prev_line = f"\n- **前序已闭环批次**：{previous_closed}" if previous_closed else ""
    range_extra = f"；{range_note}" if range_note else ""
    if status_label in ("PASS", "PASS_WITH_P2_P3") and closed_codex_rel:
        constraint_two = (
            f"  2. 本批已由 `{closed_codex_rel}` 确认 `{status_label}` 收口，严禁覆盖既有多轮原件；如需新开批次请另建目录。"
        )
    elif status_label == "NEEDS_USER_DECISION":
        constraint_two = (
            "  2. 本批已触发人工裁决熔断（`NEEDS_USER_DECISION`），严禁双方自行继续往复提交；请等待用户按三选一裁决后再决定收口、剥离辅助文件或加开新一轮。"
        )
    else:
        constraint_two = (
            f"  2. 结论写入 `{next_codex_rel}` 并更新本页状态，严禁覆盖既有多轮原件；将简短「回传给 Gemini 的确认提示词」同时附在评审文件第 6 节及对用户的聊天回复末尾（统一用 ```` ```text ```` 纯文本代码块包裹，严禁使用 `>` 引用块且正文不加多余 Markdown 反引号）。"
        )
    return f"""# Codex 本地提交 Review 交互入口

- **当前活跃评审批次**：`{batch}`（`{title}`）
- **当前分支与远端基线**：`{branch}`；远端 {remote_line}（未纳入本批的提前提交：{deferred_note}）
- **本轮冻结审查范围**：`{base_short}..{doc_short}`（代码终点 `{code_short}`，文档终点 `{doc_short}`{range_extra}）
- **终止边界（`post_review_action`）**：`{post_action}`
- **评审模式（`review_profile`）**：`{profile}`
- **当前评审状态**：**{status_label}**（{status_detail}）
- **最新送审／回复文档**：[{latest_author_rel}]({latest_author_rel})
- **最新 Codex 评审／复审**：{latest_codex_text}{prev_line}
- **仓库权威协议**：[qkeymapper-codex-review SKILL](../../.agents/skills/qkeymapper-codex-review/SKILL.md)
- **当前约束（必读）**：
  1. Reviewer 默认严格只读：仅核对真实 `git --no-optional-locks log`/`diff`、源码与已有 `out/` 产物，严禁修改任何 Git 跟踪文件、严禁 `git commit` / `git push`、严禁触发 UAC/gsudo。
{constraint_two}
  3. 严格遵守 `post_review_action={post_action}`：评审结束或发回修复时直接按约定停止／交回，不得擅自追加后续无关切片指令。
"""


def extract_previous_closed(latest_path: Path) -> str:
    """Preserve prior closed batch summary from an already-validated LATEST.md."""
    if not os.path.lexists(latest_path):
        return ""
    text = latest_path.read_text(encoding="utf-8", errors="replace")
    for line in text.splitlines():
        if line.startswith("- **前序已闭环批次**："):
            return line.split("：", 1)[1].strip()
    return ""


def compute_deferred_note(
    repo_root: Path, base_full: str, base_short: str, head_full: str, doc_short: str
) -> tuple[str | None, str | None, str]:
    """Validate range against upstream and format deferred commits string."""
    up_name, up_full = upstream_info(repo_root)
    up_short = up_full[:8] if up_full else None
    if up_full:
        if git_ancestor(repo_root, head_full, up_full):
            raise HelperError(
                f"Target range endpoint {doc_short} is already pushed to {up_name}@{up_short}."
            )
        if not git_ancestor(repo_root, up_full, base_full):
            raise HelperError(
                f"Upstream {up_name}@{up_short} is not an ancestor of base {base_short}; "
                "refusing diverged or stale unpushed range."
            )
        if up_full == base_full:
            deferred_note = "无（起点即当前基线）"
        else:
            deferred_lines = run_git(
                repo_root, "log", "--oneline", f"{up_full}..{base_full}"
            ).stdout.splitlines()
            deferred_note = (
                f"`{up_short}..{base_short}`（共 {len(deferred_lines)} 条先导本地提交延后至后续批次回顾，不纳入本批）"
            )
    else:
        deferred_note = "无远端跟踪分支（请人工核对本地起点基线）"
    return up_name, up_short, deferred_note


def cmd_init(args: argparse.Namespace) -> int:
    repo_root = find_repo_root(args.repo_root)
    batch = validate_batch_name(args.batch)

    status_out = run_git(repo_root, "status", "--porcelain").stdout.strip()
    if status_out and not args.allow_dirty:
        raise HelperError(
            "Working tree or index is not clean (pass --allow-dirty only if explicitly intended):\n"
            + status_out
        )

    cur_head_full, cur_head_short = resolve_commit(repo_root, "HEAD")
    base_full, base_short = resolve_commit(repo_root, args.base)
    head_full, doc_short = resolve_commit(repo_root, args.head)
    if base_full == head_full:
        raise HelperError(f"Empty commit range: base and head resolve to the same commit {base_short}.")
    if not git_ancestor(repo_root, base_full, head_full):
        raise HelperError(f"Base commit {base_short} is not an ancestor of {doc_short}.")
    if not git_ancestor(repo_root, head_full, cur_head_full):
        raise HelperError(
            f"Head commit {doc_short} is not an ancestor of current HEAD {cur_head_short}."
        )

    code_ref = args.code_head or args.head
    code_full, code_short = resolve_commit(repo_root, code_ref)
    if not git_ancestor(repo_root, base_full, code_full) or not git_ancestor(repo_root, code_full, head_full):
        raise HelperError("--code-head must satisfy base <= code_head <= head.")
    tail_err = check_doc_only_tail(repo_root, code_full, code_short, head_full, doc_short)
    if tail_err:
        raise HelperError(tail_err)

    up_name, up_short, deferred_note = compute_deferred_note(
        repo_root, base_full, base_short, head_full, doc_short
    )

    changed_files = changed_files_in_range(repo_root, base_full, head_full)
    if touches_handoff_task_files(changed_files) and args.profile != "handoff-plan":
        raise HelperError(
            f"Range {base_short}..{doc_short} modifies task files under handoff/<task>/; "
            "re-run with --profile handoff-plan."
        )

    log_proc = run_git(repo_root, "log", "--reverse", "--format=%H%x09%s", f"{base_full}..{head_full}")
    commits: list[tuple[str, str]] = []
    for line in log_proc.stdout.splitlines():
        if not line.strip():
            continue
        sha, _, subj = line.partition("\t")
        commits.append((sha[:8], subj))
    if not commits:
        raise HelperError(f"No commits found in range {base_short}..{doc_short}.")

    diff_stat = run_git(repo_root, "diff", "--stat", f"{base_full}..{head_full}").stdout
    diff_check_proc = run_git(repo_root, "diff", "--check", f"{base_full}..{head_full}", check=False)
    diff_check_ok = diff_check_proc.returncode == 0
    branch = current_branch(repo_root)

    # Validate ALL directory chains and existing files BEFORE any write occurs.
    review_root = validate_safe_dir_chain(repo_root, ("out", "codex_review"), create_missing=True)
    latest_path = review_root / "LATEST.md"
    previous_closed = ""
    if not args.no_update_latest and os.path.lexists(latest_path):
        validated_latest = validate_safe_existing_file(
            repo_root, ("out", "codex_review", "LATEST.md"), reject_hardlinks=True
        )
        previous_closed = extract_previous_closed(validated_latest)

    batch_dir = validate_safe_dir_chain(repo_root, ("out", "codex_review", batch), create_missing=True)
    submission_path = batch_dir / "01_gemini_submission.md"
    if os.path.lexists(submission_path):
        raise HelperError(
            f"{submission_path} already exists; refusing to overwrite existing submission."
        )

    title = args.title or batch
    today = datetime.now().strftime("%Y-%m-%d")
    submission_text = build_submission_markdown(
        batch=batch,
        branch=branch,
        upstream_name=up_name,
        upstream_short=up_short,
        deferred_note=deferred_note,
        base_short=base_short,
        code_short=code_short,
        doc_short=doc_short,
        post_action=args.post_action,
        profile=args.profile,
        title=title,
        commits=commits,
        diff_stat=diff_stat,
        diff_check_ok=diff_check_ok,
        changed_files=changed_files,
        today=today,
    )
    latest_text = (
        build_latest_markdown(
            batch=batch,
            title=title,
            branch=branch,
            upstream_name=up_name,
            upstream_short=up_short,
            deferred_note=deferred_note,
            base_short=base_short,
            code_short=code_short,
            doc_short=doc_short,
            post_action=args.post_action,
            profile=args.profile,
            status_label="WAITING_R1_REVIEW",
            status_detail="等待 Codex 第 1 轮只读评审",
            latest_author_rel=f"{batch}/01_gemini_submission.md",
            latest_codex_text=f"暂无（待写入 `{batch}/02_codex_review_r1.md`）",
            next_codex_rel=f"{batch}/02_codex_review_r1.md",
            previous_closed=previous_closed,
        )
        if not args.no_update_latest
        else ""
    )

    write_exclusive_lf(submission_path, submission_text)
    if not args.no_update_latest:
        try:
            write_atomic_lf(latest_path, latest_text)
        except OSError as exc:
            raise HelperError(
                f"Created {submission_path} (kept intact), but failed updating {latest_path} ({exc}). "
                f"Recover without touching 01_gemini_submission.md by running: "
                f"review_helper.py sync-latest --batch {batch}"
            ) from exc

    print(
        json.dumps(
            {
                "ok": True,
                "batch": batch,
                "submission": str(submission_path),
                "latest_updated": not args.no_update_latest,
                "commits": len(commits),
                "range": f"{base_short}..{doc_short}",
                "post_review_action": args.post_action,
                "review_profile": args.profile,
            },
            ensure_ascii=False,
        )
    )
    return 0


def expected_round_filename(seq: int) -> str:
    """Return canonical filename for 1-based sequence index."""
    if seq == 1:
        return "01_gemini_submission.md"
    if seq == 2:
        return "02_codex_review_r1.md"
    rnd = (seq - 1) // 2
    if seq % 2 == 1:
        return f"{seq:02d}_gemini_response_r{rnd}.md"
    return f"{seq:02d}_codex_recheck_r{rnd}.md"


def collect_safe_batch_markdown_files(
    repo_root: Path, batch: str
) -> tuple[Path, list[Path], list[str]]:
    """Safely enumerate *.md entries under out/codex_review/<batch>, rejecting reparse/hardlinks."""
    batch_dir = validate_safe_dir_chain(repo_root, ("out", "codex_review", batch), create_missing=False)
    batch_real = batch_dir.resolve()
    md_files: list[Path] = []
    errors: list[str] = []
    try:
        entries = sorted(batch_dir.iterdir(), key=lambda p: p.name)
    except OSError as exc:
        raise HelperError(f"Failed listing {batch_dir}: {exc}") from exc

    for entry in entries:
        if not entry.name.endswith(".md"):
            continue
        try:
            st = os.lstat(entry)
        except OSError as exc:
            errors.append(f"{entry}: cannot stat entry ({exc}).")
            continue
        if is_reparse_or_symlink(st):
            errors.append(f"{entry}: symlink or reparse markdown file is forbidden.")
            continue
        if not stat.S_ISREG(st.st_mode):
            errors.append(f"{entry}: non-regular markdown entry is forbidden.")
            continue
        if st.st_nlink > 1:
            errors.append(f"{entry}: hard-linked markdown file (st_nlink={st.st_nlink}) is forbidden.")
            continue
        if entry.resolve().parent != batch_real:
            errors.append(f"{entry}: resolved path leaves batch directory {batch_real}.")
            continue
        md_files.append(entry)
    return batch_dir, md_files, errors


def check_round_sequence(files: list[Path], batch_dir: Path) -> list[str]:
    """Verify strict 1-based canonical filenames and round numbering."""
    errs: list[str] = []
    parsed_items: list[tuple[int, Path]] = []
    for path in sorted(files, key=lambda p: p.name):
        match = ROUND_FILE_RE.fullmatch(path.name)
        if not match:
            errs.append(f"{path}: filename does not follow canonical round naming convention.")
            continue
        num = int(match.group(1))
        if num < 1:
            errs.append(f"{path}: sequence index must be >= 01.")
            continue
        parsed_items.append((num, path))

    parsed_items.sort(key=lambda item: (item[0], item[1].name))
    seen: set[int] = set()
    for expected_idx, (num, path) in enumerate(parsed_items, start=1):
        if num in seen:
            errs.append(f"{path}: duplicate sequence index {num:02d} in {batch_dir.name}.")
            continue
        seen.add(num)
        if num != expected_idx:
            errs.append(f"{path}: expected sequence {expected_idx:02d} without gaps, found {num:02d}.")
        expected_name = expected_round_filename(num)
        if path.name != expected_name:
            errs.append(
                f"{path}: non-canonical filename for slot {num:02d}; expected '{expected_name}'."
            )

    if not any(p.name == "01_gemini_submission.md" for p in files):
        errs.append(f"{batch_dir}: missing canonical '01_gemini_submission.md'.")
    return errs


def parse_submission_table(text: str) -> tuple[dict[str, str], list[str]]:
    """Extract backtick-keyed metadata rows from 01_gemini_submission.md, rejecting duplicates."""
    meta: dict[str, str] = {}
    errs: list[str] = []
    for line_no, line in enumerate(text.splitlines(), start=1):
        match = TABLE_KV_RE.match(line)
        if match:
            key = match.group(1)
            if key in meta:
                errs.append(f"line {line_no}: duplicate metadata row '{key}' in submission table.")
            else:
                meta[key] = match.group(2).strip()
    return meta, errs


def strip_backticks(value: str) -> str:
    """Strip single surrounding backticks from scalar markdown table/bullet cells."""
    v = value.strip()
    if len(v) >= 2 and v.startswith("`") and v.endswith("`"):
        return v[1:-1].strip()
    return v


def extract_submission_title(text: str, batch: str) -> str:
    """Extract human-readable batch title from 01_gemini_submission.md heading."""
    first = text.splitlines()[0] if text.splitlines() else ""
    match = re.match(r"^# Gemini 本地提交送审单：`[^`]+`（`([^`]+)`）", first)
    if match:
        return match.group(1)
    return batch


def check_submission_metadata(
    repo_root: Path, submission_path: Path, text: str
) -> tuple[list[str], dict[str, str]]:
    """Strictly verify frozen SHAs, branch membership, upstream, profile, and post_review_action."""
    meta, errs = parse_submission_table(text)
    for key in REQUIRED_SUBMISSION_KEYS:
        if not meta.get(key):
            errs.append(f"{submission_path}: missing required metadata row '{key}'.")
    if errs:
        return errs, {}

    post_action = strip_backticks(meta["post_review_action"])
    if post_action not in POST_ACTIONS:
        errs.append(
            f"{submission_path}: invalid post_review_action '{post_action}'; expected one of {POST_ACTIONS}."
        )

    profile = strip_backticks(meta["review_profile"])
    if profile not in PROFILES:
        errs.append(
            f"{submission_path}: invalid review_profile '{profile}'; expected one of {PROFILES}."
        )

    range_match = HEX_RANGE_RE.match(meta["review_range"])
    if not range_match:
        errs.append(
            f"{submission_path}: review_range must start with fixed `<hex>..<hex>` SHAs "
            f"(got {meta['review_range']!r}); drifting refs like HEAD are forbidden."
        )
        return errs, {}

    base_raw, doc_range_raw = range_match.group(1), range_match.group(2)
    code_raw = strip_backticks(meta["code_head"])
    doc_raw = strip_backticks(meta["doc_head"])
    if not HEX_SHA_RE.fullmatch(code_raw):
        errs.append(f"{submission_path}: code_head must be a hex SHA (got {meta['code_head']!r}).")
        return errs, {}
    if not HEX_SHA_RE.fullmatch(doc_raw):
        errs.append(f"{submission_path}: doc_head must be a hex SHA (got {meta['doc_head']!r}).")
        return errs, {}

    try:
        base_full, base_short = resolve_commit(repo_root, base_raw)
        range_end_full, range_end_short = resolve_commit(repo_root, doc_range_raw)
        code_full, code_short = resolve_commit(repo_root, code_raw)
        doc_full, doc_short = resolve_commit(repo_root, doc_raw)
        cur_head_full, cur_head_short = resolve_commit(repo_root, "HEAD")
    except HelperError as exc:
        errs.append(f"{submission_path}: {exc}")
        return errs, {}

    if doc_full != range_end_full:
        errs.append(
            f"{submission_path}: doc_head ({doc_short}) does not match review_range endpoint ({range_end_short})."
        )
    if base_full == doc_full:
        errs.append(f"{submission_path}: review_range {base_short}..{doc_short} is empty.")
    if not git_ancestor(repo_root, base_full, code_full) or not git_ancestor(repo_root, code_full, doc_full):
        errs.append(
            f"{submission_path}: commits must satisfy base ({base_short}) <= code_head ({code_short}) <= doc_head ({doc_short})."
        )
    else:
        tail_err = check_doc_only_tail(repo_root, code_full, code_short, doc_full, doc_short)
        if tail_err:
            errs.append(f"{submission_path}: {tail_err}")
    if not git_ancestor(repo_root, doc_full, cur_head_full):
        errs.append(
            f"{submission_path}: doc_head ({doc_short}) does not belong to current HEAD ({cur_head_short}) history."
        )

    branch_val = strip_backticks(meta["branch"])
    actual_branch = current_branch(repo_root)
    if actual_branch != "DETACHED" and branch_val != actual_branch:
        errs.append(
            f"{submission_path}: branch '{branch_val}' does not match active branch '{actual_branch}'."
        )

    if profile == "general" and touches_handoff_task_files(changed_files_in_range(repo_root, base_full, doc_full)):
        errs.append(
            f"{submission_path}: review_profile is 'general' but {base_short}..{doc_short} touches handoff/<task>/ files."
        )

    up_name, up_full = upstream_info(repo_root)
    remote_raw = meta["remote_tracking"].strip()
    deferred_raw = meta["deferred_commits"].strip()
    if up_full:
        up_short = up_full[:8]
        recorded_full: str | None = None
        recorded_short: str | None = None
        recorded_valid = False
        remote_match = REMOTE_META_RE.fullmatch(remote_raw)
        if not remote_match:
            errs.append(
                f"{submission_path}: remote_tracking must record `<ref>` @ `<hex>` (got {remote_raw!r})."
            )
        else:
            recorded_ref, recorded_sha_raw = remote_match.group(1), remote_match.group(2)
            try:
                recorded_full, recorded_short = resolve_commit(repo_root, recorded_sha_raw)
                if up_name and recorded_ref != up_name:
                    errs.append(
                        f"{submission_path}: remote_tracking ref '{recorded_ref}' differs from upstream '{up_name}'."
                    )
                if not git_ancestor(repo_root, recorded_full, up_full):
                    errs.append(
                        f"{submission_path}: remote_tracking SHA {recorded_short} is not reachable from current "
                        f"upstream {up_name}@{up_short}; unpushed or diverged commits cannot be recorded as remote_tracking."
                    )
                else:
                    recorded_valid = True
            except HelperError as exc:
                errs.append(f"{submission_path}: {exc}")
        if git_ancestor(repo_root, doc_full, up_full):
            errs.append(
                f"{submission_path}: doc_head ({doc_short}) is already reachable from upstream {up_name}@{up_short}."
            )
        upstream_is_base_ancestor = git_ancestor(repo_root, up_full, base_full)
        if not upstream_is_base_ancestor:
            errs.append(
                f"{submission_path}: upstream {up_name}@{up_short} is not an ancestor of base ({base_short})."
            )
        else:
            # Submission is append-only: validate frozen deferred range against the submission's
            # recorded upstream baseline (which may precede current upstream after fast-forward pushes).
            def_up_full = recorded_full if recorded_valid else up_full
            def_up_short = recorded_short if recorded_valid else up_short
            errs.extend(
                validate_deferred_field(
                    repo_root,
                    deferred_raw,
                    expected_up_full=def_up_full,
                    expected_up_short=def_up_short,
                    base_full=base_full,
                    base_short=base_short,
                    has_upstream=True,
                    context=f"{submission_path}: deferred_commits",
                )
            )
    else:
        if not remote_raw.startswith("无远端跟踪分支") or REMOTE_META_RE.fullmatch(remote_raw):
            errs.append(
                f"{submission_path}: repository has no upstream branch; remote_tracking must explicitly state 无远端跟踪分支."
            )
        errs.extend(
            validate_deferred_field(
                repo_root,
                deferred_raw,
                expected_up_full=None,
                expected_up_short=None,
                base_full=base_full,
                base_short=base_short,
                has_upstream=False,
                context=f"{submission_path}: deferred_commits",
            )
        )

    parsed_info = {
        "title": extract_submission_title(text, submission_path.parent.name),
        "branch": branch_val,
        "base_full": base_full,
        "base_short": base_short,
        "code_full": code_full,
        "code_short": code_short,
        "doc_full": doc_full,
        "doc_short": doc_short,
        "post_review_action": post_action,
        "review_profile": profile,
    }
    return errs, parsed_info


CM_OPEN_FENCE_RE = re.compile(r"^( {0,3})(`{3,}|~{3,})(.*)$")
CM_CLOSE_FENCE_RE = re.compile(r"^( {0,3})(`{3,}|~{3,})[ \t]*$")
CM_H2_RE = re.compile(r"^ {0,3}##(?:[ \t]|$)")
CM_HR_RE = re.compile(r"^ {0,3}(?:(?:-[ \t]*){3,}|(?:\*[ \t]*){3,}|(?:_[ \t]*){3,})$")


def extract_markdown_header_lines(text: str) -> list[str]:
    """Return top-level header lines before the first H2/thematic break, per CommonMark fences."""
    header_lines: list[str] = []
    fence_char: str | None = None
    fence_len = 0

    for line in text.splitlines():
        if fence_char is not None:
            close_match = CM_CLOSE_FENCE_RE.match(line)
            if close_match:
                marker = close_match.group(2)
                if marker[0] == fence_char and len(marker) >= fence_len:
                    fence_char = None
                    fence_len = 0
            continue

        open_match = CM_OPEN_FENCE_RE.match(line)
        if open_match:
            marker = open_match.group(2)
            info = open_match.group(3)
            # CommonMark §4.5: backtick info strings cannot contain backticks (so ```inline``` is a paragraph).
            if not (marker[0] == "`" and "`" in info):
                fence_char = marker[0]
                fence_len = len(marker)
                continue

        if CM_H2_RE.match(line) or CM_HR_RE.match(line):
            break
        header_lines.append(line)

    return header_lines


def check_author_response_file(
    repo_root: Path,
    resp_path: Path,
    text: str,
    prev_doc_full: str,
    prev_doc_short: str,
    prev_code_full: str,
    prev_code_short: str,
    expected_post_action: str,
    base_full: str,
    base_short: str,
    review_profile: str,
    prev_reviewer_verdict: str | None = None,
) -> tuple[list[str], dict[str, str]]:
    """Validate 03/05/... author response frozen commit chain, user_decision, code_head, and post_review_action."""
    errs: list[str] = []
    if prev_reviewer_verdict in ("PASS", "PASS_WITH_P2_P3"):
        errs.append(
            f"{resp_path}: cannot append author response after closed verdict '{prev_reviewer_verdict}'; open a new batch instead."
        )
        return errs, {}

    range_vals: list[str] = []
    post_vals: list[str] = []
    code_vals: list[str] = []
    decision_vals: list[str] = []
    for line in extract_markdown_header_lines(text):
        m_range = RESP_RANGE_RE.match(line)
        if m_range:
            range_vals.append(m_range.group(1).strip())
        m_post = RESP_POST_RE.match(line)
        if m_post:
            post_vals.append(m_post.group(1).strip())
        m_code = RESP_CODE_HEAD_RE.match(line)
        if m_code:
            code_vals.append(m_code.group(1).strip())
        m_dec = RESP_USER_DECISION_RE.match(line)
        if m_dec:
            decision_vals.append(m_dec.group(1).strip())

    if len(range_vals) != 1:
        errs.append(
            f"{resp_path}: expected exactly 1 '- **前置基线 → 新增本地提交**：' header line, found {len(range_vals)}."
        )
    if len(post_vals) != 1:
        errs.append(
            f"{resp_path}: expected exactly 1 '- **`post_review_action`**：' header line, found {len(post_vals)}."
        )
    if len(code_vals) > 1:
        errs.append(
            f"{resp_path}: expected at most 1 '- **`code_head`**：' header line, found {len(code_vals)}."
        )

    user_decision = ""
    if prev_reviewer_verdict == "NEEDS_USER_DECISION":
        if len(decision_vals) != 1:
            errs.append(
                f"{resp_path}: response following NEEDS_USER_DECISION must declare exactly 1 "
                "'- **`user_decision`**：`option_a`/`option_b`/`option_c`' header line, "
                f"found {len(decision_vals)}."
            )
        else:
            m_dec_val = USER_DECISION_VAL_RE.fullmatch(decision_vals[0])
            if not m_dec_val:
                errs.append(
                    f"{resp_path}: invalid user_decision {decision_vals[0]!r}; "
                    f"expected leading backticked token in {USER_DECISIONS}."
                )
            else:
                user_decision = m_dec_val.group(1)
    elif decision_vals:
        errs.append(
            f"{resp_path}: '- **`user_decision`**：' header line is only allowed when responding to NEEDS_USER_DECISION."
        )

    if errs:
        return errs, {}

    post_action = strip_backticks(post_vals[0])
    if post_action != expected_post_action:
        errs.append(
            f"{resp_path}: post_review_action '{post_action}' differs from submission '{expected_post_action}'."
        )

    range_match = HEX_RANGE_RE.match(range_vals[0])
    if not range_match:
        errs.append(
            f"{resp_path}: response commit range must start with fixed `<hex>..<hex>` (got {range_vals[0]!r})."
        )
        return errs, {}

    r_prev_raw, r_new_raw = range_match.group(1), range_match.group(2)
    try:
        r_prev_full, r_prev_short = resolve_commit(repo_root, r_prev_raw)
        r_new_full, r_new_short = resolve_commit(repo_root, r_new_raw)
        cur_head_full, cur_head_short = resolve_commit(repo_root, "HEAD")
    except HelperError as exc:
        errs.append(f"{resp_path}: {exc}")
        return errs, {}

    if r_prev_full != prev_doc_full:
        errs.append(
            f"{resp_path}: response baseline {r_prev_short} must match previous author endpoint {prev_doc_short}."
        )
    if user_decision == "option_a":
        if r_new_full != prev_doc_full:
            errs.append(
                f"{resp_path}: user_decision=option_a accepts the original frozen range without new commits; "
                f"expected {prev_doc_short}..{prev_doc_short}, got {r_prev_short}..{r_new_short}."
            )
    else:
        if r_prev_full == r_new_full:
            errs.append(f"{resp_path}: response range {r_prev_short}..{r_new_short} is empty.")
        if not git_ancestor(repo_root, r_prev_full, r_new_full):
            errs.append(
                f"{resp_path}: previous endpoint {r_prev_short} is not an ancestor of {r_new_short}."
            )
    if not git_ancestor(repo_root, r_new_full, cur_head_full):
        errs.append(
            f"{resp_path}: endpoint {r_new_short} does not belong to current HEAD ({cur_head_short}) history."
        )
    _, up_full = upstream_info(repo_root)
    if up_full and git_ancestor(repo_root, r_new_full, up_full):
        errs.append(
            f"{resp_path}: endpoint {r_new_short} is already reachable from upstream {up_full[:8]}."
        )
    if review_profile == "general" and touches_handoff_task_files(
        changed_files_in_range(repo_root, base_full, r_new_full)
    ):
        errs.append(
            f"{resp_path}: review_profile is 'general' but cumulative range {base_short}..{r_new_short} touches handoff/<task>/ files."
        )

    code_bounds_ok = True
    if not code_vals:
        if user_decision == "option_a":
            r_code_full, r_code_short = prev_code_full, prev_code_short
        else:
            r_code_full, r_code_short = r_new_full, r_new_short
    else:
        code_raw = strip_backticks(code_vals[0])
        if not HEX_SHA_RE.fullmatch(code_raw):
            errs.append(f"{resp_path}: code_head must be a hex SHA (got {code_vals[0]!r}).")
            return errs, {}
        try:
            r_code_full, r_code_short = resolve_commit(repo_root, code_raw)
        except HelperError as exc:
            errs.append(f"{resp_path}: {exc}")
            return errs, {}
        if user_decision == "option_a":
            if r_code_full != prev_code_full:
                errs.append(
                    f"{resp_path}: user_decision=option_a adds no commits, so code_head ({r_code_short}) "
                    f"must match previous frozen code_head ({prev_code_short})."
                )
                code_bounds_ok = False
        else:
            if not git_ancestor(repo_root, base_full, r_code_full) or not git_ancestor(
                repo_root, r_code_full, r_new_full
            ):
                errs.append(
                    f"{resp_path}: code_head ({r_code_short}) must satisfy base ({base_short}) <= code_head <= doc_head ({r_new_short})."
                )
                code_bounds_ok = False
            if not git_ancestor(repo_root, prev_code_full, r_code_full):
                errs.append(
                    f"{resp_path}: code_head ({r_code_short}) regresses before previous frozen code_head ({prev_code_short})."
                )
                code_bounds_ok = False

    if code_bounds_ok and git_ancestor(repo_root, r_code_full, r_new_full):
        tail_err = check_doc_only_tail(repo_root, r_code_full, r_code_short, r_new_full, r_new_short)
        if tail_err:
            errs.append(f"{resp_path}: {tail_err}")

    return errs, {
        "prev_short": r_prev_short,
        "doc_full": r_new_full,
        "doc_short": r_new_short,
        "code_full": r_code_full,
        "code_short": r_code_short,
        "user_decision": user_decision,
    }


def parse_markdown_h2_sections(text: str) -> list[tuple[str, list[str]]]:
    """Extract top-level '## ' sections outside fenced code blocks."""
    sections: list[tuple[str, list[str]]] = []
    cur_heading: str | None = None
    cur_lines: list[str] = []
    fence_char: str | None = None
    fence_len = 0

    for line in text.splitlines():
        fence_match = FENCE_RE.match(line)
        if fence_match:
            marker = fence_match.group(1)
            if fence_char is None:
                fence_char = marker[0]
                fence_len = len(marker)
            elif marker[0] == fence_char and len(marker) >= fence_len:
                fence_char = None
                fence_len = 0
            continue
        if fence_char is not None:
            continue
        h2_match = re.match(r"^##\s+(.+?)\s*$", line)
        if h2_match:
            if cur_heading is not None:
                sections.append((cur_heading, cur_lines))
            cur_heading = h2_match.group(1).strip()
            cur_lines = []
        elif cur_heading is not None:
            cur_lines.append(line)

    if cur_heading is not None:
        sections.append((cur_heading, cur_lines))
    return sections


def check_reviewer_file(
    repo_root: Path,
    review_path: Path,
    text: str,
    *,
    base_full: str,
    base_short: str,
    expected_code_full: str,
    expected_code_short: str,
    expected_doc_full: str,
    expected_doc_short: str,
    expected_post_action: str,
    expected_profile: str,
    pair_author_decision: str = "",
) -> tuple[list[str], dict[str, str]]:
    """Validate 02/04/06/... Reviewer Section 1 frozen endpoints and Section 2 canonical verdict."""
    errs: list[str] = []
    sections = parse_markdown_h2_sections(text)
    sec1_list = [lines for heading, lines in sections if re.fullmatch(r"1\.\s*(?:评审|复审)元信息", heading)]
    sec2_list = [lines for heading, lines in sections if re.fullmatch(r"2\.\s*(?:总体)?结论", heading)]

    if len(sec1_list) != 1:
        errs.append(
            f"{review_path}: expected exactly 1 '## 1. 评审元信息' / '## 1. 复审元信息' section, found {len(sec1_list)}."
        )
    if len(sec2_list) != 1:
        errs.append(
            f"{review_path}: expected exactly 1 '## 2. 总体结论' / '## 2. 结论' section, found {len(sec2_list)}."
        )
    if errs:
        return errs, {}

    sec1_text = "\n".join(sec1_list[0])
    if DRIFT_HEAD_RANGE_RE.search(sec1_text):
        errs.append(
            f"{review_path}: Section 1 contains drifting '..HEAD' range; expected fixed SHA range."
        )

    resolved_ranges: list[tuple[str, str]] = []
    for m_rng in BACKTICK_RANGE_RE.finditer(sec1_text):
        a_raw, b_raw = m_rng.group(1), m_rng.group(2)
        try:
            a_full, _ = resolve_commit(repo_root, a_raw)
            b_full, _ = resolve_commit(repo_root, b_raw)
        except HelperError as exc:
            errs.append(f"{review_path}: Section 1 range `{a_raw}..{b_raw}` invalid ({exc}).")
            continue
        resolved_ranges.append((a_full, b_full))
        if a_full == base_full and b_full not in (expected_doc_full, expected_code_full):
            errs.append(
                f"{review_path}: Section 1 range `{a_raw}..{b_raw}` conflicts with frozen range `{base_short}..{expected_doc_short}`."
            )

    if (base_full, expected_doc_full) not in resolved_ranges:
        errs.append(
            f"{review_path}: Section 1 must record frozen range `{base_short}..{expected_doc_short}`."
        )

    code_tokens: list[str] = []
    for pat in (
        re.compile(r"`code_head\s*=\s*(?:doc_head\s*=\s*)?([^`]+)`"),
        re.compile(r"`doc_head\s*=\s*code_head\s*=\s*([^`]+)`"),
        re.compile(r"`code_head`\s*(?:[:：=]|为)?\s*`([^`]+)`"),
        re.compile(r"(?:^|[\s（(，,、])(?:代码终点|代码)\s*(?:[:：=]|为)?\s*`([^`]+)`"),
    ):
        for m in pat.finditer(sec1_text):
            code_tokens.append(m.group(1).strip())

    code_range_explicit = False
    for m_cr in re.finditer(
        r"(?:冻结|实际)?代码范围\s*(?:[:：=]|为)?\s*`([0-9a-fA-F]{7,40})\.\.([0-9a-fA-F]{7,40})`",
        sec1_text,
    ):
        code_range_explicit = True
        cr_base_raw, cr_end_raw = m_cr.group(1), m_cr.group(2)
        try:
            cr_base_full, cr_base_short = resolve_commit(repo_root, cr_base_raw)
            cr_end_full, cr_end_short = resolve_commit(repo_root, cr_end_raw)
        except HelperError as exc:
            errs.append(f"{review_path}: Section 1 code range `{cr_base_raw}..{cr_end_raw}` invalid ({exc}).")
            continue
        if cr_base_full != base_full or cr_end_full != expected_code_full:
            errs.append(
                f"{review_path}: Section 1 code range `{cr_base_short}..{cr_end_short}` does not match frozen `{base_short}..{expected_code_short}`."
            )

    for tok in code_tokens:
        if not HEX_SHA_RE.fullmatch(tok):
            errs.append(f"{review_path}: Section 1 code_head '{tok}' must be a hex SHA.")
            continue
        try:
            tok_full, tok_short = resolve_commit(repo_root, tok)
        except HelperError as exc:
            errs.append(f"{review_path}: Section 1 code_head '{tok}' invalid ({exc}).")
            continue
        if tok_full != expected_code_full:
            errs.append(
                f"{review_path}: Section 1 code_head ({tok_short}) does not match expected frozen code_head ({expected_code_short})."
            )

    if expected_code_full != expected_doc_full and not code_tokens and not code_range_explicit:
        errs.append(
            f"{review_path}: Section 1 must explicitly record frozen code_head ({expected_code_short}) when code_head differs from doc_head."
        )

    doc_tokens: list[str] = []
    for pat in (
        re.compile(r"`doc_head\s*=\s*(?:code_head\s*=\s*)?([^`]+)`"),
        re.compile(r"`code_head\s*=\s*doc_head\s*=\s*([^`]+)`"),
        re.compile(r"`doc_head`\s*(?:[:：=]|为)?\s*`([^`]+)`"),
        re.compile(r"(?:^|[\s（(，,、])(?:文档终点|文档)\s*(?:[:：=]|为)?\s*`([^`]+)`"),
    ):
        for m in pat.finditer(sec1_text):
            doc_tokens.append(m.group(1).strip())

    for tok in doc_tokens:
        if not HEX_SHA_RE.fullmatch(tok):
            errs.append(f"{review_path}: Section 1 doc_head '{tok}' must be a hex SHA.")
            continue
        try:
            tok_full, tok_short = resolve_commit(repo_root, tok)
        except HelperError as exc:
            errs.append(f"{review_path}: Section 1 doc_head '{tok}' invalid ({exc}).")
            continue
        if tok_full != expected_doc_full:
            errs.append(
                f"{review_path}: Section 1 doc_head ({tok_short}) does not match expected frozen doc_head ({expected_doc_short})."
            )

    for m_pa in re.finditer(
        r"`post_review_action\s*=\s*([^`]+)`|`post_review_action`\s*(?:[:：=]|为)?\s*`([^`]+)`",
        sec1_text,
    ):
        pa_val = (m_pa.group(1) or m_pa.group(2) or "").strip()
        if pa_val != expected_post_action:
            errs.append(
                f"{review_path}: Section 1 post_review_action '{pa_val}' differs from submission '{expected_post_action}'."
            )

    for m_pr in re.finditer(
        r"`review_profile\s*=\s*([^`]+)`|`review_profile`\s*(?:[:：=]|为)?\s*`([^`]+)`",
        sec1_text,
    ):
        pr_val = (m_pr.group(1) or m_pr.group(2) or "").strip()
        if pr_val != expected_profile:
            errs.append(
                f"{review_path}: Section 1 review_profile '{pr_val}' differs from submission '{expected_profile}'."
            )

    verdicts: list[str] = []
    for line in sec2_list[0]:
        stripped = line.strip()
        if not stripped:
            continue
        m_v = REVIEW_VERDICT_LINE_RE.match(stripped)
        if m_v:
            verdicts.append(m_v.group(1))

    if len(verdicts) != 1:
        errs.append(
            f"{review_path}: expected exactly 1 canonical verdict (**PASS**, **PASS_WITH_P2_P3**, **CHANGES_REQUESTED**, or **NEEDS_USER_DECISION**) in Section 2, found {len(verdicts)}."
        )
        return errs, {}

    if pair_author_decision == "option_a" and verdicts[0] == "CHANGES_REQUESTED":
        errs.append(
            f"{review_path}: cannot return CHANGES_REQUESTED after user_decision=option_a; "
            "close with PASS_WITH_P2_P3/PASS on the original frozen range or stay paused with NEEDS_USER_DECISION."
        )

    if errs:
        return errs, {}

    return errs, {"verdict": verdicts[0], "filename": review_path.name}


def evaluate_batch_chain(
    repo_root: Path, parsed_texts: dict[str, tuple[Path, str]]
) -> dict[str, Any]:
    """Validate 01 -> 02 -> 03 -> ... author/reviewer chain and compute expected batch state."""
    errs: list[str] = []
    sub_path, sub_text = parsed_texts["01_gemini_submission.md"]
    sub_errs, sub_info = check_submission_metadata(repo_root, sub_path, sub_text)
    errs.extend(sub_errs)
    if not sub_info:
        return {
            "errors": errs,
            "submission_info": {},
            "latest_author_info": {},
            "latest_codex_name": None,
            "expected_status": None,
            "max_seq": 1,
            "resp_shas": [],
        }

    by_seq: dict[int, tuple[Path, str]] = {}
    for name, item in parsed_texts.items():
        m = ROUND_FILE_RE.fullmatch(name)
        if m:
            seq = int(m.group(1))
            if seq not in by_seq:
                by_seq[seq] = item

    author_by_seq: dict[int, dict[str, str]] = {1: dict(sub_info)}
    reviewer_by_seq: dict[int, dict[str, str]] = {}
    prev_doc_full = sub_info["doc_full"]
    prev_doc_short = sub_info["doc_short"]
    prev_code_full = sub_info["code_full"]
    prev_code_short = sub_info["code_short"]
    resp_shas: list[tuple[int, str, str]] = []

    for seq in sorted(by_seq):
        path, text = by_seq[seq]
        if seq == 1:
            continue
        if seq % 2 == 1:
            prev_rev = reviewer_by_seq.get(seq - 1)
            prev_verdict = prev_rev["verdict"] if prev_rev else None
            r_errs, r_info = check_author_response_file(
                repo_root,
                path,
                text,
                prev_doc_full,
                prev_doc_short,
                prev_code_full,
                prev_code_short,
                sub_info["post_review_action"],
                sub_info["base_full"],
                sub_info["base_short"],
                sub_info["review_profile"],
                prev_reviewer_verdict=prev_verdict,
            )
            errs.extend(r_errs)
            if r_info:
                prev_doc_full = r_info["doc_full"]
                prev_doc_short = r_info["doc_short"]
                prev_code_full = r_info["code_full"]
                prev_code_short = r_info["code_short"]
                author_by_seq[seq] = r_info
                resp_shas.append(((seq - 1) // 2, r_info["doc_short"], r_info.get("user_decision", "")))
        else:
            pair_author = author_by_seq.get(seq - 1)
            if pair_author:
                rev_errs, rev_info = check_reviewer_file(
                    repo_root,
                    path,
                    text,
                    base_full=sub_info["base_full"],
                    base_short=sub_info["base_short"],
                    expected_code_full=pair_author["code_full"],
                    expected_code_short=pair_author["code_short"],
                    expected_doc_full=pair_author["doc_full"],
                    expected_doc_short=pair_author["doc_short"],
                    expected_post_action=sub_info["post_review_action"],
                    expected_profile=sub_info["review_profile"],
                    pair_author_decision=pair_author.get("user_decision", ""),
                )
                errs.extend(rev_errs)
                if rev_info:
                    reviewer_by_seq[seq] = rev_info

    max_seq = max(by_seq) if by_seq else 1
    latest_author_seq = max_seq if max_seq % 2 == 1 else max_seq - 1
    latest_codex_seq = None if max_seq == 1 else (max_seq if max_seq % 2 == 0 else max_seq - 1)

    latest_author_name = expected_round_filename(latest_author_seq)
    author_entry = author_by_seq.get(latest_author_seq)
    if author_entry is None:
        # Fallback to latest valid author state so downstream reporting stays explicit.
        fallback_seq = max(author_by_seq)
        author_entry = author_by_seq[fallback_seq]

    latest_author_info = {
        "author_filename": latest_author_name,
        "code_full": author_entry["code_full"],
        "code_short": author_entry["code_short"],
        "doc_full": author_entry["doc_full"],
        "doc_short": author_entry["doc_short"],
        "has_response": latest_author_seq >= 3,
        "user_decision": author_entry.get("user_decision", ""),
    }

    latest_codex_name: str | None = None
    if latest_codex_seq is not None and latest_codex_seq in by_seq:
        latest_codex_name = by_seq[latest_codex_seq][0].name
    elif latest_codex_seq is not None:
        latest_codex_name = expected_round_filename(latest_codex_seq)

    expected_status: str | None
    if max_seq == 1:
        expected_status = "WAITING_R1_REVIEW"
    elif max_seq % 2 == 1:
        expected_status = f"WAITING_R{(max_seq - 1) // 2}_RECHECK"
    else:
        rev_entry = reviewer_by_seq.get(max_seq)
        expected_status = rev_entry["verdict"] if rev_entry else None

    return {
        "errors": errs,
        "submission_info": sub_info,
        "latest_author_info": latest_author_info,
        "latest_codex_name": latest_codex_name,
        "expected_status": expected_status,
        "max_seq": max_seq,
        "resp_shas": resp_shas,
    }


def check_latest_pointer(
    repo_root: Path,
    latest_path: Path,
    latest_text: str,
    batch: str,
    submission_info: dict[str, str],
    latest_author_info: dict[str, Any],
    latest_codex_name: str | None = None,
    expected_status: str | None = None,
) -> list[str]:
    """Strictly verify LATEST.md fields against canonical submission, author responses, and reviewer verdicts."""
    errs: list[str] = []
    fields: dict[str, str] = {}
    for line_no, line in enumerate(latest_text.splitlines(), start=1):
        if line.startswith("- **") and "**：" in line:
            label_part, _, val_part = line.partition("**：")
            label = label_part[4:].strip()
            if label in fields:
                errs.append(f"{latest_path}:{line_no}: duplicate field '{label}' in LATEST.md.")
            else:
                fields[label] = val_part.strip()

    active_val = fields.get("当前活跃评审批次", "")
    if not active_val.startswith(f"`{batch}`"):
        errs.append(
            f"{latest_path}: active batch field must start with `{batch}` (found {active_val!r})."
        )

    branch_remote_val = fields.get("当前分支与远端基线", "")
    br_match = LATEST_BRANCH_REMOTE_RE.fullmatch(branch_remote_val)
    if not br_match:
        errs.append(
            f"{latest_path}: 当前分支与远端基线 must match canonical format "
            "`<branch>`；远端 <remote>（未纳入本批的提前提交：<deferred>） "
            f"(found {branch_remote_val!r})."
        )
    else:
        l_branch, l_remote_raw, l_deferred_raw = (
            br_match.group(1).strip(),
            br_match.group(2).strip(),
            br_match.group(3).strip(),
        )
        expected_branch = submission_info.get("branch", "")
        if expected_branch and l_branch != expected_branch:
            errs.append(
                f"{latest_path}: branch '{l_branch}' does not match submission branch '{expected_branch}'."
            )
        actual_branch = current_branch(repo_root)
        if actual_branch != "DETACHED" and l_branch != actual_branch:
            errs.append(
                f"{latest_path}: branch '{l_branch}' does not match active branch '{actual_branch}'."
            )

        up_name, up_full = upstream_info(repo_root)
        if up_full:
            up_short = up_full[:8]
            m_lrem = REMOTE_META_RE.fullmatch(l_remote_raw)
            if not m_lrem:
                errs.append(
                    f"{latest_path}: remote tracking must record `<ref>` @ `<hex>` (found {l_remote_raw!r})."
                )
            else:
                l_ref, l_sha_raw = m_lrem.group(1), m_lrem.group(2)
                if up_name and l_ref != up_name:
                    errs.append(
                        f"{latest_path}: remote ref '{l_ref}' differs from current upstream '{up_name}'."
                    )
                try:
                    l_up_full, l_up_short = resolve_commit(repo_root, l_sha_raw)
                    if l_up_full != up_full:
                        errs.append(
                            f"{latest_path}: remote SHA {l_up_short} differs from current upstream "
                            f"{up_name}@{up_short}; run sync-latest to refresh LATEST.md."
                        )
                except HelperError as exc:
                    errs.append(f"{latest_path}: {exc}")
            if git_ancestor(repo_root, up_full, submission_info["base_full"]):
                errs.extend(
                    validate_deferred_field(
                        repo_root,
                        l_deferred_raw,
                        expected_up_full=up_full,
                        expected_up_short=up_short,
                        base_full=submission_info["base_full"],
                        base_short=submission_info["base_short"],
                        has_upstream=True,
                        context=f"{latest_path}: 当前分支与远端基线 deferred_commits",
                    )
                )
        else:
            if l_remote_raw != "无远端跟踪分支":
                errs.append(
                    f"{latest_path}: repository has no upstream branch; expected '无远端跟踪分支' (found {l_remote_raw!r})."
                )
            errs.extend(
                validate_deferred_field(
                    repo_root,
                    l_deferred_raw,
                    expected_up_full=None,
                    expected_up_short=None,
                    base_full=submission_info["base_full"],
                    base_short=submission_info["base_short"],
                    has_upstream=False,
                    context=f"{latest_path}: 当前分支与远端基线 deferred_commits",
                )
            )

    post_val = strip_backticks(fields.get("终止边界（`post_review_action`）", ""))
    expected_post = submission_info.get("post_review_action", "")
    if expected_post and post_val != expected_post:
        errs.append(
            f"{latest_path}: post_review_action '{post_val}' does not match submission '{expected_post}'."
        )

    profile_val = strip_backticks(fields.get("评审模式（`review_profile`）", ""))
    expected_profile = submission_info.get("review_profile", "")
    if expected_profile and profile_val != expected_profile:
        errs.append(
            f"{latest_path}: review_profile '{profile_val}' does not match submission '{expected_profile}'."
        )

    status_field = fields.get("当前评审状态", "")
    status_match = LATEST_STATUS_RE.match(status_field)
    if not status_match:
        errs.append(
            f"{latest_path}: 当前评审状态 must start with bold **<STATUS>** (found {status_field!r})."
        )
    elif expected_status is not None and status_match.group(1) != expected_status:
        errs.append(
            f"{latest_path}: 当前评审状态 '{status_match.group(1)}' conflicts with verified batch state '{expected_status}'."
        )

    expected_author_rel = f"{batch}/{latest_author_info['author_filename']}"
    sub_doc_field = fields.get("最新送审／回复文档", "") or fields.get("最新送审文档", "")
    expected_md_link = f"[{expected_author_rel}]({expected_author_rel})"
    if sub_doc_field != expected_md_link:
        errs.append(
            f"{latest_path}: 最新送审／回复文档 must bind exact active author link '{expected_md_link}' (found {sub_doc_field!r})."
        )

    codex_field = fields.get("最新 Codex 评审／复审", "")
    if latest_codex_name is None:
        if not codex_field.startswith("暂无") or MD_LINK_RE.search(codex_field):
            errs.append(
                f"{latest_path}: 最新 Codex 评审／复审 must report 暂无 before first review file exists (found {codex_field!r})."
            )
    else:
        expected_codex_rel = f"{batch}/{latest_codex_name}"
        expected_codex_link = f"[{expected_codex_rel}]({expected_codex_rel})"
        if codex_field != expected_codex_link:
            errs.append(
                f"{latest_path}: 最新 Codex 评审／复审 must bind exact active reviewer link '{expected_codex_link}' (found {codex_field!r})."
            )

    range_val = fields.get("本轮冻结审查范围", "")
    range_match = re.match(
        r"^`([0-9a-fA-F]{7,40})\.\.([0-9a-fA-F]{7,40})`.*代码终点\s*`([0-9a-fA-F]{7,40})`.*文档终点\s*`([0-9a-fA-F]{7,40})`",
        range_val,
    )
    if not range_match:
        errs.append(
            f"{latest_path}: 本轮冻结审查范围 must record fixed `<base>..<doc>` with code & doc hex SHAs."
        )
        return errs

    l_base_raw, l_end_raw, l_code_raw, l_doc_raw = range_match.groups()
    try:
        l_base_full, l_base_short = resolve_commit(repo_root, l_base_raw)
        l_end_full, l_end_short = resolve_commit(repo_root, l_end_raw)
        l_code_full, l_code_short = resolve_commit(repo_root, l_code_raw)
        l_doc_full, l_doc_short = resolve_commit(repo_root, l_doc_raw)
        cur_head_full, cur_head_short = resolve_commit(repo_root, "HEAD")
    except HelperError as exc:
        errs.append(f"{latest_path}: {exc}")
        return errs

    if l_base_full != submission_info["base_full"]:
        errs.append(
            f"{latest_path}: base {l_base_short} differs from submission base {submission_info['base_short']}."
        )
    if l_end_full != l_doc_full:
        errs.append(
            f"{latest_path}: range endpoint {l_end_short} differs from doc_head {l_doc_short}."
        )
    if l_doc_full != latest_author_info["doc_full"]:
        errs.append(
            f"{latest_path}: doc_head ({l_doc_short}) does not match {latest_author_info['author_filename']} endpoint ({latest_author_info['doc_short']})."
        )
    if l_code_full != latest_author_info["code_full"]:
        errs.append(
            f"{latest_path}: code_head ({l_code_short}) does not match {latest_author_info['author_filename']} frozen code_head ({latest_author_info['code_short']})."
        )
    if not git_ancestor(repo_root, l_base_full, l_code_full) or not git_ancestor(repo_root, l_code_full, l_doc_full):
        errs.append(
            f"{latest_path}: commits must satisfy base <= code_head <= doc_head."
        )
    else:
        tail_err = check_doc_only_tail(repo_root, l_code_full, l_code_short, l_doc_full, l_doc_short)
        if tail_err:
            errs.append(f"{latest_path}: {tail_err}")
    if not git_ancestor(repo_root, l_doc_full, cur_head_full):
        errs.append(
            f"{latest_path}: doc_head ({l_doc_short}) does not belong to current HEAD ({cur_head_short})."
        )
    if expected_profile == "general" and touches_handoff_task_files(
        changed_files_in_range(repo_root, l_base_full, l_doc_full)
    ):
        errs.append(
            f"{latest_path}: review_profile is 'general' but range {l_base_short}..{l_doc_short} touches handoff/<task>/ files."
        )
    return errs


def _repo_rel_parts_from_arg(repo_root: Path, raw_file: str) -> tuple[str, ...]:
    """Convert raw --files CLI argument to safe relative path parts inside repo_root."""
    if not raw_file or "\x00" in raw_file:
        raise HelperError(f"Invalid file argument: {raw_file!r}")
    # Inspect raw segments for intermediate Windows drives/colons before Path concatenation.
    raw_norm = raw_file.replace("\\", "/")
    if not Path(raw_file).is_absolute() and ":" in raw_norm:
        raise HelperError(f"Non-relative drive or colon path rejected: {raw_file!r}")
    p = Path(raw_file)
    if p.is_absolute():
        try:
            rel = p.relative_to(repo_root)
        except ValueError as exc:
            raise HelperError(f"Refusing path outside repository root: {raw_file}") from exc
    else:
        rel = p
    if rel.drive or rel.is_absolute():
        raise HelperError(f"Refusing non-relative path: {raw_file}")
    parts = [part for part in rel.parts if part not in ("", ".")]
    if not parts:
        raise HelperError(f"Empty path argument rejected: {raw_file!r}")
    for part in parts:
        validate_safe_rel_part(part)
    return tuple(parts)


def cmd_check(args: argparse.Namespace) -> int:
    repo_root = find_repo_root(args.repo_root)
    if args.files is not None and (args.batch or args.strict_meta or args.check_latest):
        raise HelperError("--files cannot be combined with --batch, --strict-meta, or --check-latest.")

    errors: list[str] = []
    warnings: list[str] = []
    checked_files: list[str] = []

    if args.files is not None:
        if not args.files:
            raise HelperError("--files requires at least one file path.")
        for raw_file in args.files:
            try:
                rel_parts = _repo_rel_parts_from_arg(repo_root, raw_file)
                safe_path = validate_safe_existing_file(repo_root, rel_parts, reject_hardlinks=True)
            except HelperError as exc:
                errors.append(str(exc))
                continue
            text, fmt_errs = read_text_lf_strict(safe_path)
            errors.extend(fmt_errs)
            if text is not None:
                errors.extend(check_markdown_links(repo_root, safe_path, text))
            checked_files.append(str(safe_path))
    else:
        if not args.batch:
            raise HelperError("Specify either --batch <name> or --files <path...>.")
        batch = validate_batch_name(args.batch)
        batch_dir, md_files, enum_errors = collect_safe_batch_markdown_files(repo_root, batch)
        errors.extend(enum_errors)
        if not md_files and not enum_errors:
            raise HelperError(f"No valid regular markdown files found in {batch_dir}")

        errors.extend(check_round_sequence(md_files, batch_dir))

        parsed_texts: dict[str, tuple[Path, str]] = {}
        for path in md_files:
            text, fmt_errs = read_text_lf_strict(path)
            errors.extend(fmt_errs)
            if text is not None:
                errors.extend(check_markdown_links(repo_root, path, text))
                parsed_texts[path.name] = (path, text)
            checked_files.append(str(path))

        submission_info: dict[str, str] = {}
        latest_author_info: dict[str, Any] = {}
        latest_codex_name: str | None = None
        expected_status: str | None = None

        if args.strict_meta or args.check_latest:
            if "01_gemini_submission.md" not in parsed_texts:
                if args.check_latest:
                    errors.append(f"{batch_dir}: --check-latest requires readable canonical '01_gemini_submission.md'.")
            else:
                chain = evaluate_batch_chain(repo_root, parsed_texts)
                errors.extend(chain["errors"])
                submission_info = chain["submission_info"]
                latest_author_info = chain["latest_author_info"]
                latest_codex_name = chain["latest_codex_name"]
                expected_status = chain["expected_status"]
                reviewer_rounds = chain["max_seq"] // 2
                option_a_closing = (
                    latest_author_info.get("user_decision") == "option_a"
                    and chain["max_seq"] % 2 == 1
                )
                if (
                    not chain["errors"]
                    and not option_a_closing
                    and expected_status is not None
                    and expected_status not in ("PASS", "PASS_WITH_P2_P3", "NEEDS_USER_DECISION")
                ):
                    if reviewer_rounds >= REWORK_ESCALATION_ROUND_LIMIT:
                        warnings.append(
                            f"{batch_dir}: review has reached {reviewer_rounds} reviewer rounds "
                            f"(>= {REWORK_ESCALATION_ROUND_LIMIT}, status={expected_status}); "
                            "sustained rework threshold reached—if Core P0/P1 defects keep recurring, "
                            "prefer NEEDS_USER_DECISION to escalate a three-way decision to the user."
                        )
                    elif reviewer_rounds >= SOFT_REVIEW_ROUND_BUDGET:
                        warnings.append(
                            f"{batch_dir}: review has reached the soft round budget "
                            f"({reviewer_rounds} reviewer rounds, status={expected_status}); "
                            "continue only for genuinely newly introduced or newly exposed reproducible "
                            "Core P0/P1 defects—otherwise escalate with NEEDS_USER_DECISION."
                        )

        if args.check_latest:
            try:
                latest_path = validate_safe_existing_file(
                    repo_root, ("out", "codex_review", "LATEST.md"), reject_hardlinks=True
                )
            except HelperError as exc:
                errors.append(str(exc))
            else:
                text, fmt_errs = read_text_lf_strict(latest_path)
                errors.extend(fmt_errs)
                if text is not None:
                    errors.extend(check_markdown_links(repo_root, latest_path, text))
                    if submission_info and latest_author_info:
                        errors.extend(
                            check_latest_pointer(
                                repo_root,
                                latest_path,
                                text,
                                batch,
                                submission_info,
                                latest_author_info,
                                latest_codex_name=latest_codex_name,
                                expected_status=expected_status,
                            )
                        )
                checked_files.append(str(latest_path))

    result = {
        "ok": len(errors) == 0,
        "checked_count": len(checked_files),
        "error_count": len(errors),
        "warning_count": len(warnings),
        "errors": errors,
        "warnings": warnings,
    }
    if args.json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        print(
            f"CHECK {'PASS' if result['ok'] else 'FAIL'}: "
            f"{result['checked_count']} files, {result['error_count']} errors, {result['warning_count']} warnings"
        )
        for item in errors:
            print(f"ERROR: {item}")
        for item in warnings:
            print(f"WARN: {item}")
    return 0 if result["ok"] else 1


def cmd_sync_latest(args: argparse.Namespace) -> int:
    """Safely rebuild out/codex_review/LATEST.md strictly derived from verified batch artifacts."""
    repo_root = find_repo_root(args.repo_root)
    batch = validate_batch_name(args.batch)

    batch_dir, md_files, enum_errors = collect_safe_batch_markdown_files(repo_root, batch)
    if enum_errors:
        raise HelperError("; ".join(enum_errors))
    seq_errs = check_round_sequence(md_files, batch_dir)
    if seq_errs:
        raise HelperError("; ".join(seq_errs))

    parsed_texts: dict[str, tuple[Path, str]] = {}
    for path in md_files:
        text, fmt_errs = read_text_lf_strict(path)
        if text is None or fmt_errs:
            raise HelperError("; ".join(fmt_errs))
        parsed_texts[path.name] = (path, text)

    chain = evaluate_batch_chain(repo_root, parsed_texts)
    if chain["errors"] or chain["expected_status"] is None:
        raise HelperError("; ".join(chain["errors"]) or "Unable to derive canonical review status.")

    sub_info = chain["submission_info"]
    latest_author_info = chain["latest_author_info"]
    latest_codex_name = chain["latest_codex_name"]
    expected_status = chain["expected_status"]
    max_seq = chain["max_seq"]
    resp_shas = chain["resp_shas"]

    if args.status is not None and args.status != expected_status:
        raise HelperError(
            f"Requested --status '{args.status}' conflicts with verified batch state "
            f"'{expected_status}' (latest canonical file: {expected_round_filename(max_seq)})."
        )
    status_label = expected_status

    code_short = latest_author_info["code_short"]
    doc_full = latest_author_info["doc_full"]
    doc_short = latest_author_info["doc_short"]
    latest_author_name = latest_author_info["author_filename"]
    first_sub_short = sub_info["doc_short"]

    up_name, up_short, deferred_note = compute_deferred_note(
        repo_root, sub_info["base_full"], sub_info["base_short"], doc_full, doc_short
    )

    next_codex_seq = max_seq + 1 if max_seq % 2 == 1 else max_seq + 2
    next_codex_file = expected_round_filename(next_codex_seq)
    next_codex_rel = f"{batch}/{next_codex_file}"

    if args.detail:
        status_detail = args.detail
    elif status_label == "WAITING_R1_REVIEW":
        status_detail = "等待 Codex 第 1 轮只读评审"
    elif (m_wait := WAITING_RECHECK_RE.fullmatch(status_label)) is not None:
        rnd = m_wait.group(1)
        latest_dec = latest_author_info.get("user_decision", "")
        if latest_dec == "option_a":
            status_detail = f"r{rnd} 用户裁决 option_a（沿用原冻结提交 {doc_short}），等待 Codex r{rnd} 确认收口"
        elif latest_dec in ("option_b", "option_c"):
            status_detail = f"r{rnd} 按用户裁决 {latest_dec} 已提交（{doc_short}），等待 Codex r{rnd} 复审"
        else:
            status_detail = f"r{rnd} 修复已提交（{doc_short}），等待 Codex r{rnd} 复审"
    elif status_label in ("PASS", "PASS_WITH_P2_P3"):
        status_detail = (
            f"{latest_codex_name} 已确认 {status_label}（{sub_info['base_short']}..{doc_short}），"
            f"按 {sub_info['post_review_action']} 处理"
        )
    elif status_label == "NEEDS_USER_DECISION":
        status_detail = (
            f"{latest_codex_name} 触发人工裁决熔断（NEEDS_USER_DECISION），"
            "暂停双端自动往复，待用户按三选一裁决后继续"
        )
    else:
        status_detail = f"{latest_codex_name} 结论为 CHANGES_REQUESTED，待 Author 核实修复后报复审"

    latest_codex_text = (
        f"[{batch}/{latest_codex_name}]({batch}/{latest_codex_name})"
        if latest_codex_name
        else f"暂无（待写入 `{batch}/{next_codex_file}`）"
    )
    range_parts = [f"首送 `{first_sub_short}`"]
    for rnd, sha, dec in resp_shas:
        if dec == "option_a":
            range_parts.append(f"r{rnd} 裁决 option_a（沿用 `{sha}`）")
        elif dec in ("option_b", "option_c"):
            range_parts.append(f"r{rnd} 裁决 {dec} `{sha}`")
        else:
            range_parts.append(f"r{rnd} 修复 `{sha}`")
    range_note = " + ".join(range_parts) if resp_shas else ""

    review_root = validate_safe_dir_chain(repo_root, ("out", "codex_review"), create_missing=False)
    latest_path = review_root / "LATEST.md"
    previous_closed = ""
    if os.path.lexists(latest_path):
        validated_latest = validate_safe_existing_file(
            repo_root, ("out", "codex_review", "LATEST.md"), reject_hardlinks=True
        )
        previous_closed = extract_previous_closed(validated_latest)

    closed_codex_rel = (
        f"{batch}/{latest_codex_name}"
        if status_label in ("PASS", "PASS_WITH_P2_P3") and latest_codex_name
        else None
    )

    latest_text = build_latest_markdown(
        batch=batch,
        title=sub_info["title"],
        branch=sub_info["branch"],
        upstream_name=up_name,
        upstream_short=up_short,
        deferred_note=deferred_note,
        base_short=sub_info["base_short"],
        code_short=code_short,
        doc_short=doc_short,
        post_action=sub_info["post_review_action"],
        profile=sub_info["review_profile"],
        status_label=status_label,
        status_detail=status_detail,
        latest_author_rel=f"{batch}/{latest_author_name}",
        latest_codex_text=latest_codex_text,
        next_codex_rel=next_codex_rel,
        previous_closed=previous_closed,
        range_note=range_note,
        closed_codex_rel=closed_codex_rel,
    )
    write_atomic_lf(latest_path, latest_text)
    print(
        json.dumps(
            {
                "ok": True,
                "batch": batch,
                "latest": str(latest_path),
                "range": f"{sub_info['base_short']}..{doc_short}",
                "code_head": code_short,
                "doc_head": doc_short,
                "status": status_label,
                "latest_author": f"{batch}/{latest_author_name}",
                "latest_codex": f"{batch}/{latest_codex_name}" if latest_codex_name else None,
            },
            ensure_ascii=False,
        )
    )
    return 0


def cmd_status(args: argparse.Namespace) -> int:
    repo_root = find_repo_root(args.repo_root)
    review_root = probe_safe_dir_chain(repo_root, ("out", "codex_review"))

    _, head_short = resolve_commit(repo_root, "HEAD")
    branch = current_branch(repo_root)
    up_name, up_full = upstream_info(repo_root)
    dirty = bool(run_git(repo_root, "status", "--porcelain").stdout.strip())

    batches: list[dict[str, Any]] = []
    skipped_entries: list[str] = []
    if review_root is not None:
        review_real = review_root.resolve()
        for entry in sorted(review_root.iterdir(), key=lambda p: p.name):
            if entry.name.startswith("."):
                continue
            try:
                st = os.lstat(entry)
            except OSError:
                continue
            if is_reparse_or_symlink(st):
                skipped_entries.append(f"{entry.name} (reparse/symlink skipped)")
                continue
            if not stat.S_ISDIR(st.st_mode):
                continue
            if entry.resolve().parent != review_real:
                skipped_entries.append(f"{entry.name} (outside review_root skipped)")
                continue
            files: list[str] = []
            for child in sorted(entry.iterdir(), key=lambda p: p.name):
                if not child.name.endswith(".md"):
                    continue
                try:
                    cst = os.lstat(child)
                except OSError:
                    continue
                if is_reparse_or_symlink(cst) or not stat.S_ISREG(cst.st_mode) or cst.st_nlink > 1:
                    skipped_entries.append(f"{entry.name}/{child.name} (unsafe entry skipped)")
                    continue
                files.append(child.name)
            batches.append({"batch": entry.name, "files": files})

    latest_excerpt = ""
    latest_exists = False
    if review_root is not None and os.path.lexists(review_root / "LATEST.md"):
        safe_latest = validate_safe_existing_file(
            repo_root, ("out", "codex_review", "LATEST.md"), reject_hardlinks=True
        )
        latest_exists = True
        latest_text, fmt_errs = read_text_lf_strict(safe_latest)
        if latest_text is None:
            raise HelperError("; ".join(fmt_errs))
        latest_excerpt = latest_text.strip()

    payload = {
        "repo_root": str(repo_root),
        "branch": branch,
        "head": head_short,
        "upstream": f"{up_name}@{up_full[:8]}" if up_name and up_full else None,
        "dirty": dirty,
        "latest_exists": latest_exists,
        "batches": batches,
        "skipped_entries": skipped_entries,
    }
    if args.json:
        print(json.dumps(payload, indent=2, ensure_ascii=False))
    else:
        print(
            f"Repo={repo_root} | Branch={branch} | HEAD={head_short} | "
            f"Upstream={payload['upstream']} | Dirty={dirty}"
        )
        print(f"Batches under out/codex_review/: {len(batches)}")
        for b in batches:
            print(f"  - {b['batch']}: {', '.join(b['files'])}")
        for s in skipped_entries:
            print(f"WARN: skipped {s}")
        if latest_excerpt:
            print("--- LATEST.md ---")
            print(latest_excerpt)
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Non-elevated helper for out/codex_review/ Gemini <-> Codex commit review workflows."
    )
    sub = parser.add_subparsers(dest="command", required=True)

    p_init = sub.add_parser("init", help="Initialize out/codex_review/<batch>/01_gemini_submission.md & LATEST.md")
    p_init.add_argument("--batch", required=True, help="Single folder name under out/codex_review/")
    p_init.add_argument("--base", required=True, help="Frozen base commit SHA or ref (exclusive)")
    p_init.add_argument("--head", default="HEAD", help="Frozen head commit SHA or ref (inclusive)")
    p_init.add_argument("--code-head", default=None, help="Optional code head commit SHA between base and head")
    p_init.add_argument("--post-action", choices=POST_ACTIONS, default="pause_for_user")
    p_init.add_argument("--profile", choices=PROFILES, default="general")
    p_init.add_argument("--title", default=None, help="Human-readable batch title")
    p_init.add_argument("--allow-dirty", action="store_true", help="Allow dirty working tree during init")
    p_init.add_argument("--no-update-latest", action="store_true", help="Do not overwrite LATEST.md")
    p_init.add_argument("--repo-root", type=Path, default=None, help="Override repository root (for tests)")
    p_init.set_defaults(func=cmd_init)

    p_sync = sub.add_parser("sync-latest", help="Safely rebuild/recover LATEST.md from immutable batch files")
    p_sync.add_argument("--batch", required=True, help="Batch folder name under out/codex_review/")
    p_sync.add_argument(
        "--status",
        default=None,
        help="Optional assertion matching derived canonical status (rejected if conflicting)",
    )
    p_sync.add_argument("--detail", default=None, help="Override status summary text")
    p_sync.add_argument("--repo-root", type=Path, default=None, help="Override repository root (for tests)")
    p_sync.set_defaults(func=cmd_sync_latest)

    p_check = sub.add_parser("check", help="Validate review markdown encoding, LF, sequence, links, and line bounds")
    p_check.add_argument("--batch", default=None, help="Batch folder name under out/codex_review/")
    p_check.add_argument("--files", nargs="*", default=None, help="Explicit markdown files relative to repo root")
    p_check.add_argument("--check-latest", action="store_true", help="Also verify out/codex_review/LATEST.md")
    p_check.add_argument("--strict-meta", action="store_true", help="Strictly verify frozen SHAs, branch/upstream, and post_review_action")
    p_check.add_argument("--json", action="store_true", help="Emit JSON result")
    p_check.add_argument("--repo-root", type=Path, default=None, help="Override repository root (for tests)")
    p_check.set_defaults(func=cmd_check)

    p_status = sub.add_parser("status", help="Show active review status and Git unpushed state (read-only)")
    p_status.add_argument("--json", action="store_true", help="Emit JSON output")
    p_status.add_argument("--repo-root", type=Path, default=None, help="Override repository root (for tests)")
    p_status.set_defaults(func=cmd_status)

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except HelperError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
