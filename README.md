# Evolutionary Robotics, Task Sheet 1 (H-BRS, WS 2026/27)

Solo project by Alex: a neural controller, evolved with an evolutionary algorithm, that pushes buckets out of a
simulated arena. The final robot pushes out 83.2 % of the buckets on 100 held-out test layouts.

| Folder | Content |
| --- | --- |
| `simulateur_cpp/` | the code (C++ simulator, networks, fitness, EA, NEAT; Python tools), every configuration and the raw results. Build and run instructions: `simulateur_cpp/README.md` |
| `rapport/` | the report (`EvoRob_TaskSheet1_report.pdf` and `.docx`), the slides, its figures numbered as in the text (`figures/`; figure 5 is a diagram drawn in the report itself), and older drafts (`brouillons/`) |

The presentation, "Survival of the Pushiest", is in `rapport/Survival_of_the_Pushiest_slides.pdf` (exported from the online deck).

Use of AI: parts of the code and of the report were written with an AI assistant (Claude, Anthropic). Every such
part is listed in the report (section "Use of AI tools" and Appendix E), and each AI-assisted source file says so
in its header.
