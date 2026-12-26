# Workflow UI design

## What this branch adds

A new **Workflows** node in the project tree, next to **Scripts**. It lists
[taskmaestro](https://github.com/OPM/taskmaestro) workflows found on disk and
the workflows that installed packages register. For each one it
auto-generates a property editor for the config inputs, and it runs the
workflow as a subprocess that talks back to ResInsight over the existing gRPC
channel.

Workflows can also be **created and edited** in ResInsight. A graph editor
with a task palette builds the workflow from registered tasks and saves it as
a standard `workflow.yaml` + `input.yaml`.

The task classes are the source of truth. ResInsight reads the Pydantic input
and output models of each task, which are exported as JSON schemas, to build
the property editors and to check which ports can be connected. There is no
manifest file or plugin descriptor.

## Architecture at a glance

```mermaid
flowchart LR
    subgraph RI["ResInsight (C++)"]
        direction TB
        Catalog["RimWorkflowTaskCatalog"]
        Coll["RimWorkflowCollection<br/>(Installed: RimWorkflowInstalledCollection, listed in the editor)"]
        WF["RimWorkflow<br/>RimWorkflowDefinition (value struct)<br/>edits → applyEdit → undo/redo, dirty"]
        Valid["RiuWorkflowValidationRunner"]
        Job["RimWorkflowJob (one or more)<br/>RimWorkflowTaskInput (one per task)<br/>RimWorkflow&lt;Type&gt;Binding (one per config field)"]
    end
    subgraph PY["Python helper (rips.taskmaestro_helper)"]
        direction TB
        PCat["entry points → task descriptors<br/>+ registered workflows"]
        PLoad["workflow.yaml + input.yaml<br/>→ definition JSON"]
        PSave["definition JSON<br/>→ workflow.yaml + input.yaml"]
        PDesc["temp folder + taskmaestro describe"]
        PRun["run &lt;dir&gt; | run --registered &lt;id&gt;"]
    end
    PCat -- "catalog" --> Catalog
    Coll -- "load<br/>(folders in ~/.taskmaestro/workflows)" --> PLoad
    WF -- "save (stdin JSON)" --> PSave
    Valid -- "save --describe" --> PDesc
    Job -- "Run: writes input.yaml, QProcess" --> PRun
    PRun -. "JSON events → task states in the graph" .-> Job
```

The C++ side never parses YAML and doesn't import Pydantic. It only handles
JSON (Qt's `QJsonDocument`); `input.yaml` for a run is written as JSON text,
which YAML accepts. The Python helper does everything that touches YAML or
the upstream library. Every helper call goes through
`RimWorkflowHelperProcess::runSync` (or the async validation runner), which
finds the Python interpreter and decodes the single JSON document on stdout.

## The Python helper

`python -m rips.taskmaestro_helper <subcommand>`
([__main__.py](../GrpcInterface/Python/rips/taskmaestro_helper/__main__.py)).
Every subcommand except `run` prints exactly one JSON document. Output
written while task modules are imported goes to stderr. On failure the
helper exits with code 2 and prints
`{"status": "invalid", "error": {"message", "task", "field"}}`.
taskmaestro 0.4.0 or newer (below 0.5) is required (the `workflow` extra of
`rips`); a missing or older taskmaestro is reported as an import error.

| Subcommand | Purpose |
|---|---|
| `catalog [--no-workflows]` | All tasks from the `taskmaestro.tasks` entry points, as descriptors (`id`, `name`, `python_type`, `description`, `input_schema`, `output_schema`), and all workflows from `taskmaestro.workflows`. A broken plugin is reported in `errors`; the rest still load. |
| `load <dir> [--describe]` | Reads `workflow.yaml` + `input.yaml` into a definition JSON (below). |
| `save --out-dir D [--workflow-only] [--describe] [--backup]` | Reads a definition JSON on stdin and writes the YAML files atomically. `--describe` also runs `taskmaestro workflow describe` on the result, which is how validation works. |
| `export-registered <id> [--describe]` | A registered workflow as a definition JSON. |
| `run <dir>` / `run --registered <id>` | Runs a workflow (see [The run flow](#the-run-flow)). |

`schema.py` generates the task schemas. It adds `x-ri-python-type` and
`x-ri-python-bases` (the class MRO) to models and opaque types, so that C++
can check subclass relations without Python.

## The definition model

`RimWorkflowDefinition`
([RimWorkflowDefinition.h](../ApplicationLibCode/ProjectDataModel/Workflow/RimWorkflowDefinition.h))
is a plain value struct that mirrors the helper's definition JSON:

```json
{ "format": 1, "name": "resinsight_completions", "result_task": null,
  "editable": true, "readonly_reasons": [], "warnings": [],
  "header_comment": "# ...", "passthrough": {"runner": {}},
  "nodes": [{"name": "add_perf_1", "task": "resinsight.add_perforation",
             "config_fields": ["event_date", "start_md", "end_md"]}],
  "edges": [{"from": "connect_to_resinsight", "output": null,
             "to": "add_perf_1", "input": "resinsight"}],
  "inputs": {"add_perf_1": {"start_md": 3000.0}},
  "task_types": {"resinsight.add_perforation": {"...": "descriptor"}},
  "describe": {}, "describe_error": null }
```

- A `null` `output`/`input` on an edge means the whole model. `[task, field]`
  routing and fan-in (`{field: task}`) are both expressed as edges.
- `task_types` embeds the descriptor of every task used, so a workflow can
  still be edited when the catalog fails to load.
- `save` always writes `name:` on every entry and refers to tasks by instance
  name, because taskmaestro cannot resolve default names in `depends_on`.
  Linear (implicit) workflows are converted to explicit edges on load.
- The definition is never written to the `.rsp` file. Undo and redo store
  value copies (`RimWorkflow`, capped at 100 steps).

All edits are pure functions in `RimWorkflowDefinitionTools` that return
`std::expected<RimWorkflowDefinition, QString>`: `addTask`, `removeTask`,
`connect`, `disconnect`, `renameTask`, `renameWorkflow`, `setResultTask`
and `setOptionalInputConfigured`. After each edit, `normalize` re-derives the
config fields: every required input field that no edge covers becomes a
config field, as do optional fields the user has turned on.

`addTask` gives the node a unique instance name. It also auto-wires inputs of
type `RipsInstance` to a `resinsight.connect` node, which is created the first
time it is needed.

### Read-only workflows

A workflow opens read-only, showing the reasons in the editor's status line,
when:

- it is **installed** (registered by a package). Use *Duplicate as Editable*
  to get an editable copy.
- it uses features the editor does not support, such as task classes that
  cannot be imported, or nested `workflow:` entries with a taskmaestro too old
  to describe them.

Read-only workflows can still be run.

## Port typing

`RimWorkflowPortCompatibility` lists the input and output ports of a task from
its schemas. The whole model is a port with an empty name, and the opaque
`value` field of an `ObjectModel` is hidden. `isCompatible(produced, expected)`
checks the following, in order:

1. `Any` accepts everything.
2. `anyOf`: every produced option must match; at least one expected option
   must match.
3. Opaque types: the expected Python type must be among the produced type's
   bases, so `PerforationOutput` does not connect to `WellPath` even though
   both wrap `rips.WellPath`.
4. Models: compare `x-ri-python-type` against the produced bases.
5. Arrays: compare the items.
6. Scalars: `type` and `format` must be equal. bool → int is allowed;
   int → float is not. Enums must be a subset.

`canConnect` also rejects self-loops, cycles, and a whole-input edge on a task
that already has field edges (and the reverse). The error text is shown as a
tooltip while dragging.

## Workflow graph and editor

Selecting a `RimWorkflow` (or one of its jobs) shows `RiuWorkflowEditorWidget`
in a central dock tab:

- the graph (`RiuWorkflowGraphView`);
- the task palette (`RiuWorkflowTaskPalette`) to the right of the graph: a
  filter field above a tree grouped by id prefix. Drag a task onto the
  graph, or double-click it;
- a status line for load errors, read-only reasons, validation results and
  unsaved changes. A load error replaces the graph. An editable workflow that
  loads but is invalid keeps its graph, and the problem is a validation result.

Tasks and workflows are labelled by their taskmaestro `display_name`:
instance, then task class, then the name in Title Case
(`RimWorkflowTaskType::resolveDisplayName`). taskmaestro reports the name as
display name when none is set, which counts as unset. Display names are
labels only: graph nodes, edges, selections and edits use the instance
names. Explicit values round-trip through the definition (`display_name` on
the workflow and on nodes); rename, duplicate and editable copies clear them.
A renamed or duplicated task whose class has a display name gets one made from
its new name instead, as the class label would otherwise be shown.

Each port shows its name with its type below it in smaller text (from the
task schemas, as `input_types`/`output_types` in the graph JSON). The
tooltip also shows the description. Ports that hold a ResInsight object
(instance, case, view, well path, surface) show that object's project tree
icon in front of the type (`input_icons`/`output_icons`). The rips class is
found in the `x-ri-python-bases`, either directly or as `ObjectModel[Class]`
(`RimWorkflowPortCompatibility::iconResource`). Other ports show an icon for
their kind of value: string, integer, float, bool, date, file path or
directory.
These are Codicons (CC BY 4.0), kept with their licence and source in
`ApplicationExeCode/Resources/codicons`.

Workflows, job configurations, tasks and fields use Codicons too, in the
project tree, the installed workflow list and the task palette (where module
groups get a folder library icon). Installed workflows use the same icon as
the editable ones.

`RiuWorkflowGraphLayout` computes the layout: topological ranks with a Kahn
sort and longest-path ranks, then one barycenter pass to order nodes. It
tolerates cycles. The layout is always automatic; nodes moved by hand keep
their position only for the session. After an edit the viewport is kept.

In an editable workflow:

- Drag from an output port to an input port to connect. Valid targets turn
  green, invalid ones grey with the reason as a tooltip. Escape cancels.
- Unwired optional inputs are drawn as hollow ports.
- Right-click a task for Rename (F2), Set as Result Task, Optional Inputs ▸
  and Delete (Del). Right-click a connection for Delete Connection.
  Right-click the background for Add Task ▸, Undo, Redo, Save, Save As,
  Duplicate as Editable and Fit. There is no toolbar.
- Ctrl+Z/Ctrl+Y undo and redo; Ctrl+S saves.

### Collect and map

`collect` (taskmaestro 0.3) gathers several outputs into one input. In the
definition each member is a separate edge with `collect: list|dict` (and a
`key` for dicts); the order of the list edges is the list order.
`RimWorkflowPortCompatibility::resolveConnection` decides whether a drop is
a plain edge or a collect member: an input typed `list[T]` or
`dict[str, T]` collects outputs of type `T`, while an output of the whole
container type still connects directly. Collecting inputs are drawn with a
ring around the port; member edges are labelled `[i]` or with their key.
Dict keys default to the source task name and are made unique. Right-click
a member for Rename Key… (dict) or Move Earlier/Later (list).

`map` runs a task once per item of a configured mapping. Right-click a task
for Map Over… (Edit Map… when mapped) and Remove Map. The dialog picks the
mapping's config name (`over`), the inputs that receive the key (`key_as`,
must accept a string) and the value (`value_as`), and the error mode
(`fail_fast` or `collect_all`); `checkTaskMap` validates it while typing.
`taskTypeForNode` gives the effective task type of a mapped node: `key_as`
and `value_as` are no longer inputs, and the output becomes
`dict[str, Output]`. `graphTask` adds `over` as a config field and port
(`map_over: true`) typed `dict[str, <value type>]` (`mapOverSchema`).
The node is drawn as a stack with a "⟳ map over X" subtitle. The `over` value is edited with `RimWorkflowMappingBinding`: a JSON
object, or a multi-selection of cases, well paths or views keyed by name.
During a run the helper emits `map_item_state` events; the node shows
"done/seen" counts and failures, and the tooltip lists each item.

### Conditional branches

Conditional branches need a taskmaestro with `taskmaestro.conditions`
(`SwitchTask`, `ConditionTask`). A switch task outputs a `Branch` whose
`branch` field holds the chosen label; describe lists the labels as the
task's `branches`.

In the definition a node may carry a `when` guard, stored as
`RimWorkflowTaskGuard` (`source`, `field`, `op`, `values`):

| YAML form                          | `op`               |
|------------------------------------|--------------------|
| `{switch: s, case: a}` or `[a, b]` | `Case`             |
| `{switch: s, otherwise: true}`     | `Otherwise`        |
| `{ref: [t, f], equals: v}`         | `Equals`           |
| `{ref: [t, f], in: [v, …]}`        | `In`               |
| `{ref: [t, f], truthy: true/false}`| `Truthy` / `Falsy` |

A guard is a control dependency, not data. It orders the guarded task after
its source for cycle checks and layout, and a source that is used only by
guards is not a sink. `first_of` joins are edges with
`collect: "first_of"`. The input takes the output of the first alternative,
in edge order, whose task ran.

Edits: `setTaskGuard` and `checkTaskGuard` set and check a guard.
`addFirstOfMember` turns an existing plain connection into the first
alternative. `disconnect` collapses a single remaining alternative back
to a plain edge, and `connect` replaces all alternatives. `moveCollectMember`
reorders alternatives. `renameTask` updates guards and `removeTask` drops
them.

`validate` checks the following:

- the guard's source exists and is not the task itself;
- the guard does not test a field of a mapped task;
- the field exists;
- values match the field schema;
- case labels are among the `branches`;
- `otherwise` is used only on switches;
- truthy and falsy are used only on bool or optional fields;
- every switch label is covered when a switch has guards;
- `first_of` members are type compatible and not mixed with other edges.

Drawing:

- Switch tasks (`switch: true` in the graph JSON) are diamonds and show their
  labels.
- Guards are purple dash-dot control edges from the bottom of the source to
  the top of the guarded task, labelled with `when_label`.
- `first_of` inputs have a dotted ring, and their edges are labelled `1st`,
  `2nd`, ….
- Right-click a task for Run When… and Remove Condition, or a control edge
  for Edit Condition…. Dropping a compatible output on a wired input asks
  whether to replace the connection or add it as an alternative.

When running, the helper's `on_task_skip` hook emits a `task_state` event
with `state: "skipped"` and a `reason`. Skipped tasks are drawn greyed and
dashed, with the reason in the tooltip.

Selecting a task shows its `RimWorkflowTaskInput` from the displayed job in
the property view. Editing is locked while a job of the workflow is running.
During a run, task states are drawn on the nodes.

### Nested workflows

A `workflow:` entry runs a whole YAML workflow as one task. In the definition
it is an ordinary node with `nested = { workflow, workflowInput }`
(`RimWorkflowNestedRef`). Its task id is synthetic,
`workflow:<path>[?input=<path>]`, and the task type under that id is the
descriptor taskmaestro gives the wrapper task (`workflow_task`): the open
inputs of the inner workflow and the output of the inner result task. Ports,
config fields, validation, maps and conditions then work as for other tasks.
When the inner workflow cannot be wrapped yet (it is unsaved, empty, or two
inner tasks want differently typed inputs with the same name), the node has no
task type, and `taskTypeErrors[taskId]` is shown as a validation issue.

- **Open inputs.** A required ObjectModel input (`RimWorkflowPort::object`,
  `RimWorkflowSchemaTools::isObjectModel`) of an inner task that is not
  connected, covered or configured with a value is an input of the wrapper
  task (taskmaestro `Workflow.workflow_inputs`). Inputs with the same name
  are merged into one. Static validation does not report such an input, and
  the graph marks the port ⇥ (`RimWorkflowGraphPort::workflowInput`).
  Running such a workflow on its own fails with a clear message. The other
  config fields of the inner tasks are inputs of the wrapper too
  (`WorkflowInputs.config_inputs`), but never merged: a name used by several
  tasks becomes `<task>_<field>`. A value in the inner input is the default of
  the input in the task type. The outer editor derives them as config fields
  (`nestedDefaultFields` for those with a default). For compatibility, a root without config fields still
  receives the whole input when it is the only one.
- **Inherited values.** The default of such an input is
  `RimWorkflowConfigField::inheritedDefault`, which each
  `RimWorkflowFieldBinding` stores. A binding with that value has no value of
  its own (`hasOwnValue`): it is not saved or passed to runs, and
  `RimWorkflowTaskInput::syncFromFields` replaces it when the inner workflow
  changes.
- **Paths** are relative to the folder of the outer `workflow.yaml`
  (`RimWorkflow::nestedBaseDirectory()`: the source folder, or the target
  folder of an unsaved workflow). Symlinks to the folder are resolved first,
  as `..` goes to the parent of the real folder. `save --source-dir` rebases them when the
  YAML is written elsewhere (live validation, runs of unsaved edits, Save
  As). Save As also rebases the definition in memory and the undo history
  (`RimWorkflowDefinitionTools::rebaseNestedPaths`).
- **Adding** (palette *Workflows* group, drag and drop, or the graph context
  menu *Nested Workflow*): `RimWorkflow::describeNestedWorkflow` runs
  `describe-nested --yaml … --base-dir …`, then the pure edit
  `addNestedWorkflow`. The input file defaults to the inner `input.yaml`.
  A task type comes from the saved files, so a workflow with unsaved changes,
  including job values (`RimWorkflow::hasUnsavedInputValues`), is saved first
  (`RicWorkflowFeatureTools::saveBeforeNesting`).
  *Create Nested Workflow…* creates an unsaved workflow and adds a task
  running it. The first save of the new workflow completes the task
  (`withSavedNestedWorkflow`): ports, input file and connection to ResInsight.
- **Refresh.** Saving a workflow describes again the nested tasks of the other
  workflows that run it (`RimWorkflowCollection::refreshNestedTaskTypes`). The
  saved state and the undo history get the new task type too. Loading an outer
  workflow also derives the config fields of its nested tasks from the current
  inner workflows (`withNestedConfigFields`). When the config fields differ from
  the file, the outer workflow has unsaved changes, so runs use the new fields.
- **Running** reads the saved inner files. `RicWorkflowFeatureTools::runJob`
  offers to save the inner workflows with unsaved changes, at any depth
  (`RimWorkflowCollection::unsavedInnerWorkflows`). The run stops when saving
  them changes the inputs or outputs of a nested task.
- **Extract** (`extractNestedWorkflow` and `replaceWithNestedWorkflow`, pure;
  `RimWorkflow::extractNestedWorkflow` writes the new folder). The selection
  must be at least two tasks, convex (no path leaves it and comes back), with
  at most one result giving connections or conditions to the outside.
  Conditions on selected tasks cannot come from outside. Connections from
  outside may only go into object inputs; they are left open in the inner
  workflow and become connections into the nested task
  (`NestedExtraction::inputEdges`), one per input name, so the same name
  must get the same source. Object values of the selected tasks move to the
  nested task's values (`NestedExtraction::inputs`), because the inner input
  is saved without object references. The new folder is written before the
  edit, so undo keeps it.
- Nested tabs stay read-only; *Open as Workflow* selects the inner workflow
  to edit it. Installed workflows that use `as_task()` stay read-only.

## Validation

Two layers of validation run:

- **Static**, in C++ (`RimWorkflowDefinitionTools::validate`): unknown tasks,
  invalid names, required opaque inputs that are not wired (except open
  object inputs), multiple sinks
  without a result task, and so on. The results are shown as badges on the
  nodes right away.
- **Live**, through taskmaestro: `RiuWorkflowValidationRunner` waits 400 ms
  after the last edit, then runs `save --out-dir <tmp> --describe` in the
  background. A new edit kills a stale run, results for an old revision are
  dropped, and a 30 s watchdog stops hung processes.
  `RimWorkflowValidationTools::issuesFromHelperResult` maps the errors to
  tasks; anything left over goes to the status line.
- **Missing values** come from the displayed job, not from describe. The saved
  definition only carries literal values, so describe would report cases, well
  paths and views as missing. The editor replaces describe's "has no value"
  warnings with ones computed from the job's bindings
  (`RimWorkflowValidationTools::issuesWithJobValues`). They update as soon as
  a value is edited.

Running a workflow whose last validation failed asks for confirmation first.

## Saving

- **Save** writes `workflow.yaml` and `input.yaml` in the workflow folder.
  The first save makes `workflow.yaml.bak`. Before overwriting, ResInsight
  warns if the file changed on disk since it was loaded, or if the folder is
  a symlink into a git checkout.
- **Save As** and **New Workflow** ask for a name and a folder. The default
  folder is `~/.taskmaestro/workflows/<name>`; a folder elsewhere is not
  discovered on the next rescan, and ResInsight warns about that. `*.py` files
  next to the original `workflow.yaml` are copied along, so tasks given as a
  dotted path (`pipeline.MyTask`) still import.
- `input.yaml` gets the literal values of the **first job** (the "Default"
  job). Object references (cases, well paths, views) are not saved.
- YAML comments other than the leading header block are lost, and the YAML
  is reformatted.

Closing ResInsight or the project, and **Rescan Workflows**, ask before
discarding unsaved edits.

## Type / format → binding mapping

`createBinding()` dispatches in this order — first `resinsight_type` (rips
object pickers take priority), then `format`, then bare `type`. Everything
unrecognised falls through to the string binding.

| Field annotation (Pydantic, in the workflow's task)              | Helper emits                          | C++ binding                  | PdmField type                       | Renders as                              |
|------------------------------------------------------------------|---------------------------------------|------------------------------|-------------------------------------|------------------------------------------|
| `rips.EclipseCase` / `ObjectModel[rips.EclipseCase]`             | `resinsight_type: EclipseCase`        | `RimWorkflowCaseBinding`     | `PdmPtrField<RimEclipseCase*>`      | Combo box of loaded cases                |
| `rips.WellPath` / `ObjectModel[rips.WellPath]`                   | `resinsight_type: WellPath`           | `RimWorkflowWellPathBinding` | `PdmPtrField<RimWellPath*>`         | Combo box of well paths                  |
| `rips.View` / `rips.EclipseView` / wrapper                       | `resinsight_type: View`               | `RimWorkflowViewBinding`     | `PdmPtrField<RimEclipseView*>`      | Combo box of `Case / View` labels        |
| `datetime.date` / `datetime.datetime`                            | `type: string`, `format: date`*       | `RimWorkflowDateBinding`     | `PdmField<QDate>`                   | Calendar widget (`PdmUiDateEditor`)      |
| `pathlib.Path` / `pydantic.FilePath` / `pydantic.NewPath`        | `type: string`, `format: path` / `file-path` | `RimWorkflowFilePathBinding` | `PdmField<caf::FilePath>` (file mode) | Text field + `[Browse…]` (file dialog)   |
| `pydantic.DirectoryPath`                                         | `type: string`, `format: directory-path` | `RimWorkflowFilePathBinding` | `PdmField<caf::FilePath>` (dir mode)  | Text field + `[Browse…]` (folder dialog) |
| `Literal[...]` / `Enum` / `IntEnum` (also `Optional[...]`)            | `enum` (choices from `enum` / `const`) | `RimWorkflowEnumBinding`     | `PdmField<QString>` (literal text)  | Combo box of the choices; `(not set)` clears a field that is not required, `None` is offered for `Optional[...]`, a value outside the choices is kept and marked `(not a choice)`; strings are quoted when the choices mix strings and numbers |
| `list[Literal[...]]` / `list[Enum]` (items not `Optional`)           | `type: array`, `item_enum`            | `RimWorkflowEnumListBinding` | `PdmField<std::vector<QString>>` (IO off) + JSON text | Check box list (`PdmUiTreeSelectionEditor`); selected values follow the order of the choices; a single number or choice in `input.yaml` is read as a list of one value; an `Optional` list has a `None` check box |
| `bool`                                                           | `type: boolean`                       | `RimWorkflowBoolBinding`     | `PdmField<bool>`                    | Checkbox                                 |
| `int`                                                            | `type: integer`                       | `RimWorkflowIntBinding`      | `PdmField<int>`                     | Spinbox                                  |
| `float`                                                          | `type: number`                        | `RimWorkflowFloatBinding`    | `PdmField<double>`                  | Decimal text field                       |
| `dict[str, T]`, `T` = `str` / `Path` / `int` / `float` / `bool` / `EclipseCase` / `WellPath` / `View`  | `type: object`, `dict_value_type`     | `RimWorkflowDictBinding`     | `PdmChildArrayField<RimWorkflowDictEntry*>` | Table of keys and values, Add Entry / Remove buttons; an `Optional` dict has a `None` check box; a dict of a supported ResInsight object has an option list per row, like the matching single-value binding |
| `str` (or anything unrecognised)                                 | `type: string`                        | `RimWorkflowStringBinding`   | `PdmField<QString>`                 | Plain text field                         |

\*`format` extraction goes through `pydantic.TypeAdapter(field).json_schema()`
so any future Pydantic-native format Pydantic supports is picked up
automatically — no hand-maintained map. The helper reassembles `Annotated`
forms before asking, otherwise `Annotated[Path, PathType('dir')]` would lose
its `dir` marker.

`RimWorkflowFilePathBinding` is one class with an `m_selectDirectory` bool
toggled at `defineEditorAttribute` time; the same `caf::PdmField<caf::FilePath>`
flips between file-open and folder-pick dialogs based on the schema's format.

`dict_value_type` is `string`, `path`, `directory-path`, `integer`, `number`,
`boolean`, or the `resinsight_type` of a dict of a supported ResInsight object
(`EclipseCase`, `WellPath`, `View`; see `resinsightTypeFromPythonType`), e.g.
`dict[str, WellPath]`. Each row of such a dict is edited the same way as the
matching single-value field (`RimWorkflowCaseBinding`, `RimWorkflowWellPathBinding`,
`RimWorkflowViewBinding`): an option list of the live objects of that type, and
the same `{__resinsight_ref__: <type>, ...}` JSON shape. If the referenced object
is not loaded, the row shows `Unresolved: <name or id>` and retains the reference
for run time until it is cleared or replaced. These dictionaries, even empty ones,
are job inputs and are not written to shared `input.yaml`. The editable object
types are `ObjectModel` wrappers; dictionaries of bare rips objects, other models,
and optional values stay connectable ports. Integer
values are 64-bit. Rows added in the table are kept but left out of the value
until a key is entered; an empty key from `input.yaml`, or one entered in the
table, is a key. Duplicate keys are shown in red, and the last row with the key
is used. A dict that is not required is unset while no row has a key, so the model
default is used. When the model
default has entries (`dict_default_has_entries`), an empty table is an empty
dict instead. A `None` entered for an `Optional` dict or list of choices
(`nullable`) is kept, also when the model default is not `None`; editing the
rows or the selection clears it.
A value from `input.yaml` that is not a dict, or not a list for a list of
choices, is kept as it is and shown read-only until the rows or the selection
are edited. A string dict value that is a list or dict is used as its JSON text.

## Pre-filling from `input.yaml`

A binding's initial value comes from, in order:

1. the task's block in `input.yaml` (the definition's `inputs`), or
2. the field's `default=` in the Pydantic model, or
3. the `PdmField` default (empty string, 0.0, today's date, and so on).

Bindings are kept with their values when the workflow is edited, as long as
the field still has the same kind of binding (`syncTaskInputs`). Values of
fields that become wired are kept aside and restored if the field is
unwired again. Renaming a task carries its values along.

## The rips object reference round-trip

For fields typed as rips classes, the config field schema carries
`resinsight_type` but no `default` (the C++ picker provides the value
interactively). When the user picks a case in the UI and runs the job, the
C++ binding's `toJsonValue()` writes:

```yaml
{"load_model": {"case": {"__resinsight_ref__": "EclipseCase", "case_id": 0}}}
```

The reverse side, `rips.taskmaestro_helper.run.resolve_refs`
([run.py](../GrpcInterface/Python/rips/taskmaestro_helper/run.py)), walks
the YAML dict and replaces every `{__resinsight_ref__: <type>, …id…}` map
with `{"value": <live rips object>}` before handing it to
`taskmaestro.JobConfiguration`. The `"value": …` shape is exactly what
Pydantic's `ObjectModel[T]` validator accepts, so workflow authors who
declare `case: GridCase` get a real `rips.EclipseCase` injected without
any custom validator code.

ID schemes:

| `resinsight_type` | Key in the YAML map  | Resolves via                                 |
|-------------------|----------------------|----------------------------------------------|
| `EclipseCase`     | `case_id`            | `rips.Project.case(case_id=…)`              |
| `WellPath`        | `well_path_name`     | `rips.Project.well_path_by_name(…)`         |
| `View`            | `view_id`            | scan `rips.Project.views()` by `.id`        |

Whitelist lives in
[refs.py](../GrpcInterface/Python/rips/taskmaestro_helper/refs.py) — the
single source of truth for the rips types the helper recognises and
resolves. Adding a new rips-typed
picker means: extend the whitelist, add a `RimWorkflow<X>Binding` class,
register it in `createBinding()`.

## The run flow

1. The user runs a `RimWorkflowJob` (*Run* in the context menu or the
   property page).
2. `RimWorkflowJob::runJob()` checks that the gRPC port is live, finds a
   Python interpreter (`RiaPreferences::pythonExecutable()` → `python3` →
   `python`), and writes the job's values to `input.yaml` in a temp folder.
3. `RimWorkflow::prepareRunSource()` picks what to run:

   | Workflow | Command |
   |---|---|
   | Installed | `run --registered <id>` |
   | Saved, no unsaved edits | `run <workflow folder>` |
   | Unsaved edits | `run <edit folder>` with `PYTHONPATH=<original folder>` |

   The edit folder is a private temp folder holding the current revision
   (`save --workflow-only`). The files on disk are not touched until Save.
4. `RiuWorkflowJobRunner` starts the helper with
   `--input <tmp>/input.yaml --grpc-port <N> --run-id <id>`. The helper
   connects to ResInsight, resolves refs, and runs the workflow through
   `taskmaestro.Runner`. Tasks can read `RESINSIGHT_GRPC_PORT` (the port of
   the ResInsight instance that started the run) and `RESINSIGHT_EXECUTABLE`
   from the environment; `rips.Instance.find()` uses the port, so tasks
   connect to the launching instance.
5. The helper emits newline-delimited JSON events. Task state events update
   the job and the colours of the graph nodes; everything else goes to the
   log. Cancel terminates the process.

## Code layout

- C++ model: `ApplicationLibCode/ProjectDataModel/Workflow/` (`RimWorkflow*`).
- Commands: `ApplicationLibCode/Commands/WorkflowCommands/`.
- UI: `ApplicationLibCode/UserInterface/RiuWorkflow*`.
- Python helper: `GrpcInterface/Python/rips/taskmaestro_helper/`, tests in
  `GrpcInterface/Python/rips/tests/test_taskmaestro_helper*.py` (run with
  `--noconftest`).
- C++ unit tests: `ApplicationLibCode/UnitTests/RimWorkflow*-Test.cpp`,
  `RiuWorkflowGraphLayout-Test.cpp`.

Touched (existing files):

- `ApplicationLibCode/ProjectDataModel/RimProject.{h,cpp}`: the
  `workflowCollection` child field, attached at the `MainWindow.Scripts` tab
  and marked with `disableIO()`.
- `ApplicationLibCode/UserInterface/RiuMainWindow.{h,cpp}`: hosts the editor
  dock and connects graph selection to the property view.
- `ApplicationLibCode/Application/RiaGuiApplication.{h,cpp}`: asks before
  unsaved workflow edits are discarded.

## Constraints

- **gRPC server must be on.** The run command refuses to launch otherwise.
  Set in *Preferences → Python → Enable gRPC server*.
- **`PATH` must point at the Python that has `rips` and `taskmaestro`
  installed**, because `findPythonExecutable()` searches `PATH`. Either
  launch ResInsight from a shell with the venv on `PATH`, or set
  *Preferences → Python → Python Executable Location* to an absolute path.
- **Rescan to pick up changes on disk.** Use *Rescan Workflows* on the
  Workflows node after adding folders to `~/.taskmaestro/workflows/` or
  installing packages. The task catalog is cached until then.
- **The collection is not serialised** to `.rsp`. Jobs and their values
  live for one ResInsight session; save the workflow to keep the Default
  job's values in `input.yaml`.

## Where to extend

- **New rips-typed picker** (e.g. `rips.SummaryCase`): add the class to
  `RIPS_TYPE_WHITELIST` in `refs.py`, add the resolver branch to
  `make_rips_resolver` in `run.py`, add a `RimWorkflowSummaryCaseBinding`
  modelled on `RimWorkflowCaseBinding`, register it in `createBinding()`.
- **New scalar/format**: usually nothing on the Python side (TypeAdapter
  handles it). On the C++ side, add a binding subclass and a one-line
  dispatch case.
- **Change the discovery directory**: edit
  `RimWorkflowCollection::discoveryDirectory()`. A `RiaPreferences` field
  + Preferences UI would be a small follow-up if multiple roots are wanted.
- **New edit operation**: add a pure function to `RimWorkflowDefinitionTools`
  with a unit test, call it through `RiuWorkflowEditorWidget::applyEdit`, and
  add it to the graph context menu in `RiuWorkflowEditorWidget`.
- **Inner configuration per job**: object values of a nested task's inner
  workflow come only from its `workflow_input` file, loaded when the outer
  workflow is loaded. Other values can be set per job on the nested task.
