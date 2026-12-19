###############################################################################
# Build a report from a summary case and a grid model
#
# - Loads a summary file and creates three summary plots, each with subplots
# - Loads a grid model and creates two 3D views
# - Adds notes written in markdown to the plots and the views
# - Takes a snapshot of every plot and view
# - Creates a PDF and a PowerPoint presentation with the snapshots and the
#   notes, rendered from markdown (headings, lists, bold, italic and code)
#
# Usage: notes_report.py [summary_file] [grid_file] [output_folder]
#
# The default files are taken from the TestModels folder, see
# rips.test_models_path(). The report is written to the folder "notes_report"
# in the current folder unless another folder is given.
#
# Snapshots need a window system or the headless mode of ResInsight. If the
# environment variable RESINSIGHT_EXECUTABLE is set, a headless ResInsight is
# launched and closed by the script. Otherwise a running ResInsight is used.
#
# The report needs two additional packages:
#   pip install reportlab python-pptx
###############################################################################

import os
import re
import sys
from dataclasses import dataclass
from xml.sax.saxutils import escape

import rips

try:
    from pptx import Presentation
    from pptx.util import Inches, Pt
    from reportlab.lib.pagesizes import A4, landscape
    from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
    from reportlab.lib.units import cm
    from reportlab.platypus import (
        Image,
        PageBreak,
        Paragraph,
        SimpleDocTemplate,
        Table,
        TableStyle,
    )
except ImportError as error:
    sys.exit(
        f"{error}. Install the report packages with: pip install reportlab python-pptx"
    )

IMAGE_WIDTH = 1600
IMAGE_HEIGHT = 900


@dataclass
class ReportItem:
    title: str
    image_path: str
    notes: str


# The notes are markdown. The report supports this subset: headings (#), bullet
# lists (-), numbered lists (1.), **bold**, *italic*, `code` and paragraphs.
INLINE_PATTERN = re.compile(r"\*\*(.+?)\*\*|\*(.+?)\*|`(.+?)`")
HEADING_PATTERN = re.compile(r"^(#{1,6})\s+(.*)$")
BULLET_PATTERN = re.compile(r"^[-*+]\s+(.*)$")
NUMBER_PATTERN = re.compile(r"^(\d+)[.)]\s+(.*)$")


def parse_inline(text):
    """Split inline markdown into runs of (text, bold, italic, code)"""
    runs = []
    position = 0
    for match in INLINE_PATTERN.finditer(text):
        if match.start() > position:
            runs.append((text[position : match.start()], False, False, False))
        bold, italic, code = match.groups()
        if bold is not None:
            runs.append((bold, True, False, False))
        elif italic is not None:
            runs.append((italic, False, True, False))
        else:
            runs.append((code, False, False, True))
        position = match.end()
    if position < len(text):
        runs.append((text[position:], False, False, False))
    return runs


def parse_blocks(markdown):
    """Split markdown into blocks of (kind, marker, runs)

    The kind is 'heading', 'bullet', 'number' or 'paragraph'. The marker is the
    heading level, the bullet or the item number, and None for paragraphs.
    """
    blocks = []
    paragraph_lines = []

    def end_paragraph():
        if paragraph_lines:
            blocks.append(("paragraph", None, parse_inline(" ".join(paragraph_lines))))
            paragraph_lines.clear()

    for line in markdown.splitlines():
        line = line.strip()
        heading = HEADING_PATTERN.match(line)
        bullet = BULLET_PATTERN.match(line)
        number = NUMBER_PATTERN.match(line)
        if heading or bullet or number or not line:
            end_paragraph()
        if heading:
            blocks.append(
                ("heading", len(heading.group(1)), parse_inline(heading.group(2)))
            )
        elif bullet:
            blocks.append(("bullet", "\u2022", parse_inline(bullet.group(1))))
        elif number:
            blocks.append(
                ("number", number.group(1) + ".", parse_inline(number.group(2)))
            )
        elif line:
            paragraph_lines.append(line)
    end_paragraph()
    return blocks


def default_file(relative_path):
    return os.path.join(rips.test_models_path(), relative_path)


def export_snapshot(window, snapshot_folder, name):
    """Export a snapshot of a plot or a view into its own folder and return the file path"""
    folder = os.path.join(snapshot_folder, name)
    os.makedirs(folder, exist_ok=True)
    # Remove snapshots from earlier runs, so that the file found below is the one exported now
    for file in os.listdir(folder):
        if file.lower().endswith(".png"):
            os.remove(os.path.join(folder, file))
    window.export_snapshot(
        export_folder=folder, prefix=name + "_", width=IMAGE_WIDTH, height=IMAGE_HEIGHT
    )
    files = [file for file in os.listdir(folder) if file.lower().endswith(".png")]
    if not files:
        raise RuntimeError(f"No snapshot was exported to {folder}")
    return os.path.join(folder, files[0])


def create_summary_plots(project, summary_case):
    """Create three summary multi plots, each with several subplots"""
    available = set(summary_case.available_addresses().values)

    plot_definitions = [
        (
            "Field production",
            ["FOPR", "FOPT", "FWPR", "FWPT"],
            (
                "## Production profile\n\n"
                "The **oil rate** (`FOPR`) declines while the *water rate* (`FWPR`) "
                "increases.\n\n"
                "1. Oil total (`FOPT`) flattens out over time\n"
                "2. Water total (`FWPT`) grows almost linearly\n\n"
                "## Follow-up\n\n"
                "- Compare with the history before the forecast is updated\n"
                "- Check the **water cut** in the next plot"
            ),
        ),
        (
            "Field injection and pressure",
            ["FWIR", "FWIT", "FPR", "FWCT"],
            (
                "## Injection and pressure\n\n"
                "Shows the *voidage replacement* of the field:\n\n"
                "- Water injection rate (`FWIR`) and total (`FWIT`)\n"
                "- Field pressure (`FPR`)\n"
                "- Water cut (`FWCT`)\n\n"
                "**Note:** the plots share the same time axis."
            ),
        ),
        (
            "Group rates",
            ["GOPR:PRODA", "GOPT:PRODA", "GPR:PRODA", "GVPR:PRODA"],
            (
                "## Group PRODA\n\n"
                "Rates and pressure for the group `PRODA`.\n\n"
                "1. Oil rate and total (`GOPR`, `GOPT`)\n"
                "2. Pressure (`GPR`)\n"
                "3. Volume rate (`GVPR`)\n\n"
                "*Compare with the field totals.*"
            ),
        ),
    ]

    collection = project.summary_plot_collection()
    plots = []
    for title, addresses, notes in plot_definitions:
        addresses = [address for address in addresses if address in available]
        if not addresses:
            print(f"Skipping '{title}', none of its vectors are in the summary case")
            continue

        multi_plot = collection.new_summary_multi_plot(
            summary_cases=[summary_case], addresses=addresses
        )
        multi_plot.number_of_columns = 2
        multi_plot.rows_per_page = 2
        multi_plot.update()

        multi_plot.notes = notes
        # Each subplot has its own notes too
        subplots = multi_plot.descendants(rips.SummaryPlot)
        if subplots:
            subplots[0].notes = f"*First subplot of {title}:* `{addresses[0]}`"

        plots.append((title, multi_plot))
    return plots


def create_views(case):
    """Create two 3D views of the case, showing pressure and oil saturation"""
    last_time_step = max(len(case.time_steps()) - 1, 0)

    pressure_view = case.create_view()
    pressure_view.apply_cell_result(
        result_type=rips.PropertyType.DYNAMIC_NATIVE, result_variable="PRESSURE"
    )
    pressure_view.set_time_step(time_step=last_time_step)
    pressure_view.zoom_all()
    pressure_view.notes = (
        "## Pressure\n\n"
        "Cell result `PRESSURE` at the **last time step**.\n\n"
        "- Look at the pressure around the injectors\n"
        "- Look at the pressure across the faults\n\n"
        "*Add your own observations here.*"
    )

    saturation_view = case.create_view()
    saturation_view.apply_cell_result(
        result_type=rips.PropertyType.DYNAMIC_NATIVE, result_variable="SOIL"
    )
    saturation_view.set_time_step(time_step=last_time_step)
    saturation_view.zoom_all()
    saturation_view.set_camera(azimuth=135, tilt=45)
    saturation_view.notes = (
        "## Oil saturation\n\n"
        "Cell result `SOIL` at the **last time step**, seen from south-east.\n\n"
        "1. Find the areas with remaining oil\n"
        "2. Compare with the pressure view\n\n"
        "*Add your own observations here.*"
    )

    return [
        ("Pressure view", pressure_view),
        ("Oil saturation view", saturation_view),
    ]


def collect_report_items(windows, snapshot_folder):
    items = []
    for index, (title, window) in enumerate(windows, start=1):
        name = f"{index:02d}_" + "".join(c if c.isalnum() else "_" for c in title)
        image_path = export_snapshot(window, snapshot_folder, name)
        print(f"Exported snapshot: {image_path}")
        # Read the notes from ResInsight, where they are stored with the project
        items.append(ReportItem(title, image_path, window.notes))
    return items


def runs_to_reportlab(runs):
    """Convert inline runs to the markup supported by reportlab paragraphs"""
    parts = []
    for text, bold, italic, code in runs:
        part = escape(text)
        if code:
            part = f'<font face="Courier">{part}</font>'
        if bold:
            part = f"<b>{part}</b>"
        if italic:
            part = f"<i>{part}</i>"
        parts.append(part)
    return "".join(parts)


def markdown_to_flowables(markdown):
    """Render the markdown notes as reportlab flowables"""
    styles = getSampleStyleSheet()
    body = ParagraphStyle("Notes", parent=styles["BodyText"], fontSize=10, leading=13)
    list_item = ParagraphStyle(
        "NotesListItem", parent=body, leftIndent=16, bulletIndent=4, spaceAfter=2
    )

    flowables = []
    for kind, marker, runs in parse_blocks(markdown):
        text = runs_to_reportlab(runs)
        if kind == "heading":
            style = styles["Heading2"] if marker <= 2 else styles["Heading3"]
            flowables.append(Paragraph(text, style))
        elif kind in ("bullet", "number"):
            flowables.append(Paragraph(text, list_item, bulletText=marker))
        else:
            flowables.append(Paragraph(text, body))
    return flowables


def create_pdf(items, pdf_path):
    styles = getSampleStyleSheet()
    page_width, _ = landscape(A4)
    margin = 1.5 * cm
    image_width = 17 * cm
    notes_width = page_width - 2 * margin - image_width

    document = SimpleDocTemplate(
        pdf_path,
        pagesize=landscape(A4),
        leftMargin=margin,
        rightMargin=margin,
        topMargin=margin,
        bottomMargin=margin,
        title="Summary and grid report",
    )

    story = []
    for index, item in enumerate(items):
        if index > 0:
            story.append(PageBreak())
        story.append(Paragraph(escape(item.title), styles["Title"]))

        image = Image(item.image_path)
        image.drawHeight = image_width * image.imageHeight / image.imageWidth
        image.drawWidth = image_width

        # The snapshot to the left and the rendered notes to the right
        layout = Table(
            [[image, markdown_to_flowables(item.notes)]],
            colWidths=[image_width, notes_width],
        )
        layout.setStyle(
            TableStyle(
                [
                    ("VALIGN", (0, 0), (-1, -1), "TOP"),
                    ("LEFTPADDING", (1, 0), (1, 0), 0.5 * cm),
                ]
            )
        )
        story.append(layout)

    document.build(story)


def add_runs(paragraph, runs, size):
    for text, bold, italic, code in runs:
        run = paragraph.add_run()
        run.text = text
        run.font.size = Pt(size)
        run.font.bold = bold or None
        run.font.italic = italic or None
        if code:
            run.font.name = "Consolas"


def add_markdown(text_frame, markdown):
    """Render the markdown notes as paragraphs in a text frame"""
    first = True
    for kind, marker, runs in parse_blocks(markdown):
        paragraph = text_frame.paragraphs[0] if first else text_frame.add_paragraph()
        first = False
        paragraph.space_after = Pt(6)
        if kind == "heading":
            add_runs(paragraph, [(text, True, i, c) for text, _, i, c in runs], 20)
        elif kind in ("bullet", "number"):
            add_runs(paragraph, [(marker + " ", False, False, False)] + runs, 14)
        else:
            add_runs(paragraph, runs, 14)


def create_powerpoint(items, pptx_path):
    presentation = Presentation()
    presentation.slide_width = Inches(13.333)
    presentation.slide_height = Inches(7.5)
    blank_layout = presentation.slide_layouts[6]

    image_box_width = Inches(8.6)
    image_box_height = Inches(5.8)

    for item in items:
        slide = presentation.slides.add_slide(blank_layout)

        title_box = slide.shapes.add_textbox(
            Inches(0.4), Inches(0.3), Inches(12.5), Inches(0.8)
        )
        title_box.text_frame.text = item.title
        title_box.text_frame.paragraphs[0].runs[0].font.size = Pt(32)
        title_box.text_frame.paragraphs[0].runs[0].font.bold = True

        picture = slide.shapes.add_picture(item.image_path, Inches(0.4), Inches(1.3))
        scale = min(image_box_width / picture.width, image_box_height / picture.height)
        picture.width = int(picture.width * scale)
        picture.height = int(picture.height * scale)

        notes_box = slide.shapes.add_textbox(
            Inches(9.2), Inches(1.3), Inches(3.7), Inches(5.8)
        )
        notes_box.text_frame.word_wrap = True
        add_markdown(notes_box.text_frame, item.notes)

        # The notes are also available as markdown in the speaker notes
        slide.notes_slide.notes_text_frame.text = item.notes

    presentation.save(pptx_path)


def main():
    # Absolute paths, as the files are opened by ResInsight, which can have another current folder
    summary_file = os.path.abspath(
        sys.argv[1]
        if len(sys.argv) > 1
        else default_file("flow_diagnostics_test/SIMPLE_SUMMARY2.SMSPEC")
    )
    grid_file = os.path.abspath(
        sys.argv[2]
        if len(sys.argv) > 2
        else default_file("TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID")
    )
    output_folder = os.path.abspath(
        sys.argv[3] if len(sys.argv) > 3 else "notes_report"
    )
    for file in (summary_file, grid_file):
        if not os.path.isfile(file):
            sys.exit(f"Could not find the file {file}")

    launched = bool(os.environ.get("RESINSIGHT_EXECUTABLE"))
    if launched:
        resinsight = rips.Instance.launch(command_line_parameters=["--headless"])
    else:
        try:
            resinsight = rips.Instance.find()
        except rips.RipsError as error:
            sys.exit(f"Could not find a running ResInsight: {error}")

    try:
        project = resinsight.project
        summary_case = project.import_summary_case(summary_file)
        case = project.load_case(grid_file)

        windows = create_summary_plots(project, summary_case) + create_views(case)

        snapshot_folder = os.path.join(output_folder, "snapshots")
        items = collect_report_items(windows, snapshot_folder)
    finally:
        if launched:
            resinsight.exit()

    pdf_path = os.path.join(output_folder, "report.pdf")
    pptx_path = os.path.join(output_folder, "report.pptx")
    create_pdf(items, pdf_path)
    create_powerpoint(items, pptx_path)
    print(f"Created {pdf_path}")
    print(f"Created {pptx_path}")


main()
