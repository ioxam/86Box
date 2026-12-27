/*
 * CLI entry point for the headless x86-64 dynarec benchmark & validation harness.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codegen_profile.h"
#include "dynarec_harness.h"

extern int cpu_dyn_accurate_fpu_env;

static void
usage(const char *prog)
{
    fprintf(stderr,
            "Usage: %s [options]\n"
            "  --validate           Run CPU correctness suite (dynarec vs interpreter)\n"
            "  --passes <n>         Validation passes per case (default 3; code\n"
            "                       run once per pass only runs recompiled from pass 3 on)\n"
            "  --timing             Print per-pass TSC of the timing cases on several CPUs (compare two builds)\n"
            "  --tcpu <name>        Only this CPU family for --timing\n"
            "  --tcase <substr>     Only cases whose name contains this for --timing (the slow\n"
            "                       code_memory ones run only this way)\n"
            "  --random <a> <b>     Random programs, seeds a to b - 1, one line each (compare two\n"
            "                       builds); --tcpu, --passes, --softfloat and --fpu-env before it\n"
            "  --random-interp <a> <b>  The same under the interpreter\n"
            "  --softfloat          Validate with the softfloat x87 (fpu_softfloat = 1)\n"
            "  --fpu-env            cpu_dyn_accurate_fpu_env = 1: the recompiler records the x87\n"
            "                       pointers, which are then compared too\n"
            "  --only <s1,s2,..>    Validate only the cases whose name contains one of them\n"
            "  --dump <dir>         Write each case's output window, both sides, to dir\n"
            "  --verbose            Report what the softfloat cases took (#MF, #PF, sizes), and\n"
            "                       on a mismatch which sequences differ\n"
            "  --strict             Default x87: keep the known differences (see README)\n"
            "  --no-split           x87 cases: no JMP $+2 between sequences (long blocks)\n"
            "  --max-cycles <n>     Cycle limit of every case (a case must exit before it)\n"
            "  --x87-stats          List the x87 instructions compiled and left to their handler\n"
            "  --expect-compiled <l> Softfloat: these x87 forms must have been compiled, e.g.\n"
            "                       d9c0-d9c7,ddd0-dddf,dd/0 (memory forms by reg field)\n"
            "  --remap-thread       Move the link epoch from a second thread while compiled code runs\n"
            "  --link-epoch <n>     Start the link epoch of every compiled pass at n\n"
            "  --list               List deterministic benchmark workloads\n"
            "  --workload <name>    Run a single workload\n"
            "  --all                Run all benchmark workloads\n"
            "  --scale <float>      Iteration multiplier (default: 1.0)\n"
            "  --profile-csv        Emit CODEGEN_PROFILE CSV output (requires -DCODEGEN_PROFILE=ON)\n",
            prog);
}

int
main(int argc, char **argv)
{
    int         do_validate    = 0;
    int         do_timing      = 0;
    const char *tcpu           = NULL;
    const char *tcase          = NULL;
    int         do_list        = 0;
    int         do_all         = 0;
    int         profile_csv    = 0;
    double      scale          = 1.0;
    const char *workload_name  = NULL;

    /* Progress shows as it goes when piped */
    setvbuf(stdout, NULL, _IOLBF, 0);

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--validate") == 0) {
            do_validate = 1;
        } else if (strcmp(argv[i], "--timing") == 0) {
            do_timing = 1;
        } else if ((!strcmp(argv[i], "--random") || !strcmp(argv[i], "--random-interp")) && i + 2 < argc) {
            const int      interp = !strcmp(argv[i], "--random-interp");
            const uint64_t from   = strtoull(argv[++i], NULL, 0);
            const uint64_t to     = strtoull(argv[++i], NULL, 0);

            return dynarec_run_random_programs(tcpu, from, to, interp);
        } else if (strcmp(argv[i], "--remap-thread") == 0) {
            harness_remap_thread = 1;
        } else if (strcmp(argv[i], "--link-epoch") == 0 && i + 1 < argc) {
            harness_link_epoch = strtoul(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--tcpu") == 0 && i + 1 < argc) {
            tcpu = argv[++i];
        } else if (strcmp(argv[i], "--tcase") == 0 && i + 1 < argc) {
            tcase = argv[++i];
        } else if (strcmp(argv[i], "--list") == 0) {
            do_list = 1;
        } else if (strcmp(argv[i], "--all") == 0) {
            do_all = 1;
        } else if (strcmp(argv[i], "--profile-csv") == 0) {
            profile_csv = 1;
        } else if (strcmp(argv[i], "--workload") == 0 && i + 1 < argc) {
            workload_name = argv[++i];
        } else if (strcmp(argv[i], "--passes") == 0 && i + 1 < argc) {
            harness_dyn_passes = atoi(argv[++i]);
            if (harness_dyn_passes < 1)
                harness_dyn_passes = 1;
        } else if (strcmp(argv[i], "--softfloat") == 0) {
            harness_softfloat = 1;
        } else if (strcmp(argv[i], "--fpu-env") == 0) {
            cpu_dyn_accurate_fpu_env = 1;
        } else if (strcmp(argv[i], "--max-cycles") == 0 && i + 1 < argc) {
            harness_max_cycles = strtoull(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--x87-stats") == 0) {
            harness_x87_stats = 1;
        } else if (strcmp(argv[i], "--expect-compiled") == 0 && i + 1 < argc) {
            harness_expect_compiled = argv[++i];
        } else if (strcmp(argv[i], "--no-split") == 0) {
            harness_sf_nosplit = 1;
        } else if (strcmp(argv[i], "--strict") == 0) {
            harness_strict = 1;
        } else if (strcmp(argv[i], "--verbose") == 0) {
            harness_verbose = 1;
        } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
            harness_dump_dir = argv[++i];
        } else if (strcmp(argv[i], "--only") == 0 && i + 1 < argc) {
            harness_only = argv[++i];
        } else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc) {
            scale = atof(argv[++i]);
        } else {
            usage(argv[0]);
            return 1;
        }
    }

    if (do_timing)
        return dynarec_run_timing_suite(tcpu, tcase);
    if (!do_validate && !do_list && !do_all && !workload_name) {
        usage(argv[0]);
        return 1;
    }

    if (do_list) {
        dynarec_list_workloads();
        return 0;
    }
    if (do_validate) {
        if (dynarec_run_validation_suite() != 0)
            return 1;
    }
    if (workload_name) {
#ifdef CODEGEN_PROFILE
        if (profile_csv)
            codegen_profile_dump_csv_header();
#endif
        if (dynarec_run_workload_by_name(workload_name, scale, profile_csv) != 0)
            return 1;
    }
    if (do_all) {
        if (dynarec_run_all_workloads(scale, profile_csv) != 0)
            return 1;
    }

    return 0;
}
