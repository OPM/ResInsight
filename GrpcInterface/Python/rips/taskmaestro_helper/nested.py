"""The ``describe-nested`` subcommand: describe a nested workflow.

A nested workflow is a task that wraps a whole workflow, from a ``workflow:``
entry in YAML or ``Workflow.as_task()`` in a registered workflow. ResInsight
shows it in its own tab, drawn from the description.
"""

from __future__ import annotations

import argparse
import os
from collections.abc import Callable
from pathlib import Path
from typing import Any, TypeVar

import yaml
from taskmaestro.exceptions import DefinitionError

from .schema import ResInsightSchemaGenerator

T = TypeVar("T")


def nested_entries(workflow_yaml: Path) -> dict[str, dict[str, Any]]:
    """The ``workflow:`` entries of a YAML workflow, by task name.

    Paths are as written in the file, relative to its folder. A best effort:
    errors are reported by the description instead.
    """
    try:
        raw = yaml.safe_load(workflow_yaml.read_text())
        tasks = raw["workflow"]["tasks"]
    except Exception:  # noqa: BLE001
        return {}

    entries: dict[str, dict[str, Any]] = {}
    for task in tasks if isinstance(tasks, list) else []:
        if not isinstance(task, dict) or not isinstance(task.get("workflow"), str):
            continue
        name = task.get("name") or _inner_workflow_name(
            workflow_yaml.parent / task["workflow"]
        )
        entries[str(name)] = {
            "workflow": task["workflow"],
            "workflow_input": task.get("workflow_input"),
        }
    return entries


def _inner_workflow_name(workflow_yaml: Path) -> str:
    # The task is named after the inner workflow when the entry has no name
    try:
        return str(yaml.safe_load(workflow_yaml.read_text())["workflow"]["name"])
    except Exception:  # noqa: BLE001
        return workflow_yaml.stem


def _with_imports(import_dirs: list[Path], call: Callable[[], T]) -> T:
    """Call ``call`` with task modules of ``import_dirs`` importable."""
    from taskmaestro.yaml_config import workflow_imports

    if not import_dirs:
        return call()
    with workflow_imports(import_dirs[0]):
        return _with_imports(import_dirs[1:], call)


def _entry_path(path: Path, base_dir: Path) -> str:
    """``path`` as written in a ``workflow:`` entry of a file in ``base_dir``."""
    target = os.path.abspath(path)
    try:
        # The folder may be a symlink, and `..` in the YAML goes to the parent of its target
        return Path(os.path.relpath(target, os.path.realpath(base_dir))).as_posix()
    except ValueError:  # Different drives on Windows
        return Path(target).as_posix()


def nested_task_type(
    workflow_yaml: Path,
    input_yaml: Path | None,
    base_dir: Path,
    import_dirs: list[Path],
) -> dict[str, Any]:
    """The task type of a ``workflow:`` entry in a workflow file in ``base_dir``.

    Returns ``task_id`` and ``task_type``, or ``task_type_error`` (and no
    ``task_type``) when the inner workflow cannot be wrapped as a task yet.
    """
    from taskmaestro import definition as tm_definition

    workflow = _entry_path(workflow_yaml, base_dir)
    workflow_input = _entry_path(input_yaml, base_dir) if input_yaml else None
    result: dict[str, Any] = {
        "workflow": workflow,
        "workflow_input": workflow_input,
        "task_id": tm_definition.nested_task_id(workflow, workflow_input),
        "task_type": None,
        "task_type_error": None,
    }
    try:
        _, result["task_type"] = _with_imports(
            import_dirs,
            lambda: tm_definition.nested_task_type(
                base_dir,
                workflow,
                workflow_input,
                schema_generator=ResInsightSchemaGenerator,
                ancestors=(Path(os.path.realpath(base_dir / "workflow.yaml")),),
            ),
        )
    except DefinitionError as exc:
        result["task_type_error"] = exc.message
    return result


def describe_nested_yaml(
    workflow_yaml: Path,
    input_yaml: Path | None,
    import_dirs: list[Path],
    base_dir: Path | None = None,
) -> dict[str, Any]:
    """Describe the inner YAML file of a ``workflow:`` entry.

    With ``base_dir`` (the folder of the outer workflow), the result also has
    the entry's task type (see ``nested_task_type``).
    """
    from taskmaestro import definition as tm_definition

    if not workflow_yaml.is_file():
        raise DefinitionError(f"Cannot find the nested workflow '{workflow_yaml}'")

    # Task modules of the outer workflow folders must be importable too, as when
    # the outer workflow loads the inner one
    description, error = _with_imports(
        import_dirs,
        lambda: tm_definition.describe_yaml(
            workflow_yaml, input_yaml, ResInsightSchemaGenerator
        ),
    )
    name = (
        description["workflow"] if description else _inner_workflow_name(workflow_yaml)
    )
    result = {
        "name": name,
        "describe": description,
        "describe_error": error,
        "nested": nested_entries(workflow_yaml),
        "source": {"workflow_yaml": str(workflow_yaml.resolve())},
    }
    if base_dir is not None:
        result.update(
            nested_task_type(workflow_yaml, input_yaml, base_dir, import_dirs)
        )
    return result


def describe_nested_registered(
    workflow_id: str, task_path: list[str]
) -> dict[str, Any]:
    """Describe a workflow wrapped as a task in a registered workflow.

    ``task_path`` is the name of the nested task, followed by the names of
    nested tasks inside it for deeper levels.
    """
    from taskmaestro.discovery import get_registered_workflow
    from taskmaestro.exceptions import PluginLoadError
    from taskmaestro.introspection import describe_workflow

    try:
        workflow = get_registered_workflow(workflow_id)
    except PluginLoadError as exc:
        raise DefinitionError(str(exc)) from exc

    for task_name in task_path:
        tasks = dict(workflow.topological_order())
        if task_name not in tasks:
            raise DefinitionError(
                f"Workflow '{workflow.name}' has no task '{task_name}'"
            )
        # Set by taskmaestro's workflow_task(), which wraps a workflow as a task
        inner = getattr(tasks[task_name], "_inner_workflow", None)
        if inner is None:
            raise DefinitionError(f"Task '{task_name}' is not a nested workflow")
        workflow = inner

    return {
        "name": workflow.name,
        "describe": describe_workflow(
            workflow, schema_generator=ResInsightSchemaGenerator
        ),
        "describe_error": None,
        "nested": {},
        "source": {"registered_id": workflow_id, "task_path": task_path},
    }


def describe_nested_main(argv: list[str]) -> dict[str, Any]:
    parser = argparse.ArgumentParser(
        prog="describe-nested", description="Describe a nested workflow."
    )
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--yaml", type=Path, help="The inner workflow file")
    source.add_argument("--registered", help="The id of the registered workflow")
    parser.add_argument("--input", type=Path, help="The workflow_input of the entry")
    parser.add_argument(
        "--import-dir",
        type=Path,
        action="append",
        default=[],
        help="Folder with task modules (the folders of the outer workflows)",
    )
    parser.add_argument(
        "--base-dir",
        type=Path,
        help="Folder of the outer workflow file; adds the entry's task type",
    )
    parser.add_argument(
        "--task",
        action="append",
        default=[],
        help="Nested task of a registered workflow, repeated for deeper levels",
    )
    args = parser.parse_args(argv)

    if args.yaml is not None:
        result = describe_nested_yaml(
            args.yaml, args.input, args.import_dir, args.base_dir
        )
    else:
        if not args.task:
            parser.error("--registered requires --task")
        result = describe_nested_registered(args.registered, args.task)
    result["status"] = "ok"
    return result
