import os
import sys

import pytest

sys.path.insert(1, os.path.join(sys.path[0], "../../"))
import rips

import dataroot

ROFF_WITHOUT_COMPOSITE = """roff-asc
#ROFF file#
tag filedata
int byteswaptest 1
char filetype  "parameter"
char creationDate  "06/03/2020 14:25:36"
endtag
tag version
int major 2
int minor 0
endtag
tag dimensions
int nX 1
int nY 1
int nZ 4
endtag
tag parameter
char name  "Facies"
array char codeNames 2
 "Sand"
 "Shale"
array int codeValues 2
            0            1
array int data 4
            0            1            0            1
endtag
tag eof
endtag
"""


def test_append_template_with_invalid_facies_file(
    rips_instance, initialize_test, tmp_path
):
    case = rips_instance.project.load_case(
        dataroot.PATH + "/TEST10K_FLT_LGR_NNC/TEST10K_FLT_LGR_NNC.EGRID"
    )

    facies_file = tmp_path / "facies.roff"
    facies_file.write_text(ROFF_WITHOUT_COMPOSITE)

    project = rips_instance.project
    collection = project.descendants(rips.StimPlanModelTemplateCollection)[0]

    with pytest.raises(
        rips.RipsError,
        match="Code names not found for parameter 'composite'.*'Facies'",
    ):
        collection.append_stim_plan_model_template(
            eclipse_case=case,
            time_step=0,
            facies_properties_file_path=facies_file.as_posix(),
        )

    assert len(project.descendants(rips.StimPlanModelTemplate)) == 0
