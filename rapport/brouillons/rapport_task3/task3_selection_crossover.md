# 4. Selection and crossover (Task 3)

> **Draft for the report.** Text and figures prepared with an AI assistant
> (Claude) from the team's discussions and intuitions; to be reviewed,
> completed (TODO boxes) and declared in the AI-use section.

## 4.1 Approach

One generation of the evolutionary algorithm follows the usual loop:

*population evaluated → parent selection → crossover → mutation → children
evaluated → survivor selection (replacement) → next population*

Parent selection and replacement decide **who reproduces and who survives**:
together they set the **selection pressure**. Crossover and mutation create
**novelty**. The design problem is the balance between the two: too much
pressure and the population quickly becomes a set of copies of one solution
and gets stuck in a local optimum (premature convergence); too little and the
search behaves like a random search.

There is no best choice in general (*no free lunch*), so the choices below are
derived from the properties of **our** problem, established in Tasks 1 and 2:

| Property of our problem | Consequence for the operators |
|---|---|
| The fitness can be **negative** ($-1$ when the robot leaves the arena) and its **scale changes** at every stage change (Section 3.4) | parent selection must use only the **order** of the individuals, not the fitness values |
| The fitness is **noisy**: random layouts, sensor and motor noise | individuals that survive must be **re-evaluated**, otherwise lucky individuals are kept instead of good ones |
| Real-valued genes, hidden neurons that can be **permuted** without changing the behaviour (Task 1) | crossover may be harmful (competing conventions, Section 4.4): this is tested |
| One evaluation is **expensive** (about 13 ms per episode for architecture B, $K$ episodes per individual) | a **generational** scheme, where a whole population is evaluated at once, in parallel |

Some choices are not decided by reasoning alone. For these, the team wrote down
its intuitions **before** running any experiment, and an experiment decides
(Section 4.5).

## 4.2 Parent selection

### Candidates

- **Fitness-proportional (roulette wheel):** individual $i$ is chosen with
  probability $f_i / \sum_j f_j$. Historical scheme, but it is not defined for
  negative fitness values, and its pressure depends on the scale of the
  fitness: one individual far above the others takes almost all the parent
  slots, and when all fitness values are close the pressure disappears.
- **Rank-based:** the population is sorted and the probability depends on the
  rank, not on the value. Insensitive to scale and sign.
- **Tournament of size $k$:** $k$ individuals are drawn at random and the best
  of them becomes a parent; repeated for every parent slot. Insensitive to
  scale and sign; the pressure is set by a single number, $k$; no sorting.
- **Truncation:** only the best $T$ % of the population reproduce, each the
  same number of times. Very common in evolutionary robotics (Nolfi and
  Floreano, 2000), very simple, but a strong pressure.

Figure 4.1 compares the chance of each rank to be chosen for one parent slot,
in a population of 50.

![Selection pressure](figures/selection_pressure.png)
*Figure 4.1: chance of each rank to be chosen as a parent, population of 50.
Truncation (best 20 %) gives a 10 % chance to each of the 10 best and nothing
to the others. A tournament gives most of the chances to the good individuals,
but leaves a small chance to the average ones: with $k = 3$, 12.5 % of the
parents come from the worse half, and the worst individual has a chance of
about 1 in 125 000.*

A second way to compare the pressure is the **takeover time**: the number of
generations that selection alone (no crossover, no mutation) needs to fill the
whole population with copies of the best individual. With truncation, the
copies of the best are multiplied by about $1/T$ each generation, so
$t^* \approx \ln N / \ln(1/T)$; for tournament selection, Goldberg and Deb
(1991) give $t^* \approx (\ln N + \ln \ln N) / \ln k$. For $N = 50$:

| Scheme | Takeover time (generations) |
|---|---|
| truncation, best 20 % | ≈ 2.4 |
| tournament, $k = 5$ | ≈ 3.3 |
| tournament, $k = 3$ | ≈ 4.8 |
| tournament, $k = 2$ | ≈ 7.6 |

### Team intuitions (before the experiments)

> **I1.** Truncation is the scheme we knew best, but we expect it to make the
> population converge very quickly towards a single solution. With a
> tournament, individuals that are not the best can also be selected; they may
> be worse, but they keep more variety in the population.

Figure 4.1 and the takeover times support this intuition on paper: truncation
discards 80 % of the population at every generation, while a tournament with
$k = 3$ still lets average individuals reproduce from time to time. Whether
this extra diversity helps or only slows down evolution on our task is an
empirical question (experiment E1).

### Decision

- **Roulette wheel: set aside**, because our fitness is negative when the
  robot leaves the arena and changes scale between stages.
- **Rank-based: set aside for now.** It has the same advantages as a
  tournament but needs a sort and a shape for the probability curve; the
  tournament gives the same control with one parameter.
- **Truncation (best 20 %) and tournament ($k = 3$) are both kept** and
  compared in experiment E1.

### Results (experiment E1, fitness version 1)

E1 was run in the three architectures (no crossover, 5 seeds each). M1 is the
percentage of buckets pushed out by the best individual on the 20 validation
layouts at the end of the run.

| Architecture | Selection | M1 median (IQR) | Diversity (end) | One family left from generation | p (truncation vs tournament) |
|---|---|---|---|---|---|
| A | truncation | 14.3 % (0.0–16.3) | 0.13 | ≈ 5 | 0.69 |
| A | tournament | 13.3 % (11.2–20.4) | 0.19 | ≈ 11 | |
| B | truncation | 26.5 % (18.4–26.5) | 0.12 | ≈ 6 | 0.57 |
| B | tournament | 18.4 % (15.3–24.5) | 0.20 | ≈ 10 | |
| C | truncation | 23.5 % (22.4–25.5) | 0.13 | ≈ 7 | 0.42 |
| C | tournament | 20.4 % (19.4–21.4) | 0.19 | ≈ 18 | |

![E1 results](figures/results_E1_ABC.png)
*Figure 4.6: experiment E1 (fitness version 1). Median over 5 seeds, band =
inter-quartile range.*

![Lineages, truncation](figures/results_lineages_E1_truncation.png)
![Lineages, tournament](figures/results_lineages_E1_tournament.png)
*Figures 4.7 and 4.8: lineages of one run (architecture B, seed 1) with
truncation and with tournament, families re-founded every 20 generations
(M4).*

- **I1 is confirmed for the diversity**: truncation reaches a single family
  about twice as fast, and its population stays less diverse during the whole
  run (0.12–0.13 against 0.19–0.20).
- **This diversity does not give better robots**: no difference is
  significant in any architecture (p ≥ 0.42).
- **Architectures:** A is clearly below B (14.3 % against 26.5 % with
  truncation, p = 0.048, the only result close to significance), and C is not
  better than B: the hidden layer helps, the memory does not help yet. With the
  number of comparisons made, this is reported as a trend.

**Decision (team): tournament, $k = 3$.** Truncation brings no added value on
the result, and the tournament keeps about 1.5 times more diversity, which the
team wants to exploit later (creating more diversity is a next step). The
three architectures are kept in the next experiments.

## 4.3 Survivor selection (replacement)

### Candidates

- **Generational:** the children replace the whole population. The best
  individual can be lost.
- **Generational with elitism:** the same, but the $e$ best individuals are
  copied unchanged into the next generation.
- **$(\mu, \lambda)$:** $\mu$ parents produce $\lambda > \mu$ children, and the
  $\mu$ best *children* form the next population; all parents die. No
  individual lives for ever, which makes it robust to noise, but the best
  solution can be lost.
- **$(\mu + \lambda)$:** the $\mu$ best among parents *and* children survive.
  Never loses the best, strong pressure, but with a noisy fitness an
  individual that was lucky once keeps its place.
- **Steady-state:** one or two children at a time replace the worst
  individual. There are no real generations, which makes parallel evaluation
  and the per-generation curves required in Task 6 harder.
- **Diversity-preserving replacement** (crowding, niching): a child replaces
  the individual it resembles most. It needs a distance between genotypes,
  which competing conventions make unreliable (two networks with the same
  behaviour can have very different genotypes, Section 4.4).

### Team reflection

> **I2.** We first wondered whether elitism fits a tournament as well as it
> fits truncation, since with a tournament a parent is never sure to survive,
> even if all its children are worse.

Parent selection and replacement are in fact **two independent choices**:
truncation and tournament only decide who *reproduces*; whether the parents
*survive* is decided by the replacement scheme. With generational replacement,
parents die whatever the selection scheme, except the $e$ elites. Keeping the
parents whenever their children are worse is what $(\mu + \lambda)$ does, and
it can be combined with either selection scheme. We do not want it here,
because of the noise.

### Decision

**Generational replacement with elitism, $e = 2$, and re-evaluation.**

- The two best individuals are copied unchanged, so the best solution found is
  not lost by accident.
- At every generation, **all** individuals, elites included, are evaluated on
  the same $K$ new layouts (Section 3.7). An elite that was only lucky falls
  back to its real level at the next generation, instead of blocking its place
  for ever (Jin and Branke, 2005, on optimisation in noisy environments).
- A generational scheme evaluates a whole population at once, which is easy to
  run in parallel, and gives one point per generation for the curves of
  Task 6.

$(\mu, \lambda)$ is the main alternative and is **set aside for now**: it
would remove the risk of lucky elites without re-evaluation, but we prefer
not to lose the best individual. $(\mu + \lambda)$ and steady-state are set
aside for the reasons above.

## 4.4 Crossover

### Candidates

With two parents $P_1 = (a_1 \dots a_G)$ and $P_2 = (b_1 \dots b_G)$:

- **None** (mutation only): the child is a mutated copy of one parent.
- **One-point / n-point:** the genotype is cut at random positions and the
  child takes the pieces alternately from each parent. Neighbouring genes are
  inherited together, so the result depends on the **gene order** (Section
  2.6).
- **Uniform, gene by gene:** each gene comes from $P_1$ or $P_2$ with
  probability 0.5. No position bias, but every neuron becomes a mix of both
  parents.
- **Arithmetic (mean):** $child = \alpha P_1 + (1-\alpha) P_2$. Designed for
  real genes, but it shrinks the population towards its centre (loss of
  diversity), and the mean of two networks that organise their hidden neurons
  differently is usually a network that does nothing useful.
- **Blend (BLX-$\alpha$):** each gene is drawn in the interval between $a_i$
  and $b_i$, widened by $\alpha$ on each side. No shrinking, but the same
  problem as the mean with permuted networks.
- **Uniform, block by block** (*crossover of nodes*, Montana and Davis, 1989):
  the unit exchanged is a whole neuron (its incoming weights and its bias),
  not a gene. Possible here because our genes are grouped neuron by neuron
  (Section 2.6).

![Crossover operators, architecture B](figures/crossover_operators_B.png)
*Figure 4.2: crossover operators on the genotype of architecture B. Dark cells
come from parent 1, light cells from parent 2.*

### The competing conventions problem

The mapping from genotype to behaviour is **many to one**: in architectures B
and C, swapping two hidden neurons (with all their weights) gives a different
genotype for exactly the same robot. Two parents can therefore solve the task
in the same way with their neurons in a different order. Crossing them can
give a child that has two copies of one role and has lost another (Figure
4.3). This is the *competing conventions* problem (Schaffer, Whitley and
Eshelman, 1992; see also Nolfi and Floreano, 2000, p. 40). Block crossover
avoids cutting a neuron in two, but it does **not** solve this problem: it only
reduces the damage.

![Competing conventions](figures/competing_conventions.png)
*Figure 4.3: two parents with the same behaviour and their hidden neurons in a
different order. A block crossover gives a child with two bucket detectors and
no wall detector.*

Architecture A has no hidden neuron, and its two output neurons have a fixed
role (left wheel, right wheel): it does not suffer from this problem.

### Team intuitions (before the experiments)

These intuitions follow the hypotheses written in Section 2.6.

> **I3 — the wheels go together (rule R1).** The genes of the two wheel
> neurons ($y_L$ and $y_R$) should never be exchanged separately: if the child
> takes the left wheel from one parent and the right wheel from the other,
> each wheel follows a different strategy, which we expect to be catastrophic.
> The other genes (hidden neurons) seem less critical to us.
>
> **I4 — in architecture C, the memory follows its neuron (rule R2).** If the
> genes of a hidden neuron $h_j$ are exchanged, its recurrent genes $r_j$ must
> be exchanged with them.
>
> **I5 — genes are never moved (rule R3).** Crossover exchanges the values
> found at the same position in both parents; it never permutes or reorders
> genes.
>
> **I6 — crossover and selection interact.** With a tournament, the parents
> are more different from each other than with truncation, where they are all
> close to the best. We therefore expect crossover to be more chaotic with a
> tournament, at least at the beginning, but also to produce many more new
> solutions, which may be interesting.

Remarks on these rules:

- **R2 matters because of our gene order.** In architecture C, the incoming
  weights of hidden neuron $j$ are split between two blocks that are far apart
  in the genotype: $h_j$ (inputs and bias, genes $12(j-1) \dots 12j - 1$) and
  $r_j$ (memory, genes $108 + 9(j-1) \dots 108 + 9j - 1$). A block crossover
  that treats them as independent blocks gives neurons whose memory weights
  come from another parent (Figure 4.4).
- **With R1, a block crossover in architecture A is the same as no
  crossover**, since A only has the two wheel blocks. Crossover in A can only
  be tested gene by gene.
- **R3** is the usual convention for a direct encoding. Re-ordering the hidden
  neurons of one parent to match the other before crossover (an alignment
  step) is one known answer to competing conventions, set aside for now
  (Section 4.6).

![Crossover operators, architecture C](figures/crossover_operators_C.png)
*Figure 4.4: block crossover in architecture C, without and with rule R2.*

### Decision

The task sheet asks for an experiment comparing evolution with and without
crossover. We compare **four variants** on architecture B (experiment E2):

| Variant | Description |
|---|---|
| X0 | no crossover (mutation only) |
| X1 | uniform crossover, gene by gene |
| X2 | uniform crossover, block by block (hidden blocks and wheel blocks independent) |
| X3 | block by block, with rule R1 (the two wheel blocks always from the same parent) |

X1 vs X2 measures the cost of cutting neurons; X2 vs X3 tests intuition I3;
X0 vs the best of X1–X3 answers the question of the task sheet. Arithmetic and
blend crossover are **set aside**, as they suffer most from competing
conventions. One-point crossover is **set aside**: with our gene order it
keeps every neuron whole except the one where the cut falls, and it always
gives the child a beginning from one parent and an end from the other; X2
keeps all neurons whole and mixes the blocks freely.

When crossover is used, a child is produced by crossover with probability
$p_c$, otherwise it is a copy of one parent; in both cases it is then mutated
(Task 4).

### Results (experiments E2, E4, E5, fitness version 1)

Since E1 gave no clear winner, E2 was run with **both** selection schemes,
which also answers E3 (interaction between selection and crossover). M1 at the
end of the run, median (IQR), p against X0 of the same selection:

| Crossover (architecture B) | Tournament | p | Truncation | p |
|---|---|---|---|---|
| X0 none (= E1) | 18.4 % (15.3–24.5) | – | 26.5 % (18.4–26.5) | – |
| X1 uniform, gene by gene | 20.4 % (19.4–24.5) | 0.46 | 20.4 % (19.4–27.6) | 0.97 |
| X2 uniform, block by block | 21.4 % (20.4–23.5) | 0.84 | 21.4 % (16.3–25.5) | 0.64 |
| X3 block by block + R1 | 21.4 % (17.3–22.4) | 1.00 | 20.4 % (18.4–23.5) | 0.76 |

Mean M1 at generations 20 and 50 (how fast the runs start):

| | X0 | X1 | X2 | X3 |
|---|---|---|---|---|
| Tournament | 6.9 / 11.8 | 10.6 / 15.3 | 10.6 / 14.9 | 13.9 / 19.4 |
| Truncation | 6.9 / 13.1 | 11.2 / 18.0 | 8.2 / 14.1 | 11.8 / 16.5 |

| Experiment | Condition A | Condition B | p |
|---|---|---|---|
| E4 (C, X3) | without R2: 23.5 % (18.4–24.5) | with R2: 22.4 % (19.4–28.6) | 1.00 |
| E5 (A) | X0: 13.3 % (11.2–20.4) | X1: 18.4 % (18.4–18.4) | 0.69 |

![E2 results, tournament](figures/results_E2_tournament.png)
*Figure 4.9: experiment E2 with tournament selection (fitness version 1).*

- **Crossover makes the beginning faster, not the end better.** Around
  generations 20 to 50, every crossover is ahead of X0; at generation 150 all
  variants reach the same level. With crossover the population also keeps more
  diversity (0.21–0.22 against 0.20 with tournament) and more families (a
  single family only from generation 16–25, against 10).
- **No crossover is harmful**: the competing conventions problem did not make
  the children worse than the parents in a visible way (Section 2.6, B).

Hypotheses (Sections 2.6 and 4.4):

| Hypothesis | Result |
|---|---|
| A: exchanging the wheel genes separately is catastrophic (2.6) | not confirmed: X1 in A (genes of both wheels mixed) is not worse than X0 |
| I3 / R1: the wheels must go together | no visible effect (X3 = X2) |
| I4 / R2: in C, the memory follows its neuron | no visible effect |
| I5 / R3: genes never move | holds by construction |
| I6: crossover works better with a tournament | the trend goes this way (crossover slightly above X0 with tournament, not with truncation), not significant |

**Team interpretation of R1 and R2.** The population converges into a single
family within 10 to 25 generations. From then on, the two parents of a child
are close relatives, so which parent gives the wheels, or the memory of a
neuron, hardly changes anything. Rules R1 and R2 can only make a difference
when the parents are really different, i.e. with more diversity.

**Decision (team): block crossover with R1 (X3), and R2 in architecture C.**
Crossover speeds up the beginning and keeps more diversity, no variant is
harmful, and the rules keep each neuron whole; they are kept for when the
population is more diverse. In architecture A, X3 is the same as no crossover
(A only has the two wheel blocks).

## 4.5 Experimental protocol

### Why not test every combination

Two selection schemes × four crossover variants × three architectures × 5
seeds would be 120 runs, and the results would be hard to compare. We use
instead **one question per experiment**, and the winner of one experiment is
used in the next one (Figure 4.5). The weakness of this approach is that it can
miss interactions between choices; experiment E3 checks the one interaction
the team expects (I6).

![Experiment plan](figures/experiment_plan.png)
*Figure 4.5: experiment plan for Task 3.*

| Exp. | Question | Conditions | Runs |
|---|---|---|---|
| E0 | Calibration: how noisy is the fitness (choice of $K$), time per generation, are 150 generations enough to pass the first stages? | a few genomes on many layouts, one short run | — |
| E1 | Truncation or tournament? (I1) | B, no crossover: truncation 20 % / tournament $k = 3$ | 2 × 5 |
| E2 | Crossover or not, and which one? (I3) | B, selection from E1: X1 / X2 / X3 (X0 = run of E1) | 3 × 5 |
| E3 | Do selection and crossover interact? (I6) | B, best crossover of E2 with the other selection scheme | 1 × 5 |
| E4 | In C, must $r_j$ follow $h_j$? (I4) | C, block crossover with R1: without / with R2 | 2 × 5 |
| E5 (optional) | Does crossover help when there are no competing conventions? | A: X0 / X1 | 2 × 5 |

### Common settings

All conditions use the **same budget**: population $P$, $K$ episodes per
individual and $G$ generations, i.e. $P \times K \times G$ episodes per run.
Provisional values, to be confirmed by E0 and tuned in Task 5: $P = 50$,
$K = 5$, $G = 150$, $e = 2$, $p_c = 0.5$ when crossover is used, and the same
provisional Gaussian mutation in every condition (Task 4). The staged fitness
of Task 2 is used everywhere.

**Paired seeds.** Run number $s$ of every condition uses the same seed $s$:
the same initial population and the same sequence of layouts. The conditions
therefore differ only by the operator being tested.

### What is measured

The training fitness changes meaning at each stage change (Section 3.8), so it
cannot be compared between runs that are not in the same stage. Each run logs:

- **M1:** the percentage of buckets pushed out by the best individual of the
  generation on a **fixed validation set** of 20 layouts (seeds documented in
  the configuration file, different from the test set of Task 6), every 10
  generations and at the end;
- **M2:** the generation at which each stage is reached (speed of the
  curriculum);
- **M3:** the diversity of the population: mean over the genes of the
  standard deviation of the gene in the population, at every generation (to
  test I6);
- **M4 (team idea): the lineages.** Every individual of the initial population
  founds a family, and a child belongs to the family of the parent that gave it
  the most genes. A lineage figure (Muller plot) shows, generation by
  generation, how many individuals each family has: many thin bands is a
  diverse population, a few wide bands is a converging one. It shows directly
  how fast truncation and tournament converge (I1) and whether crossover keeps
  more families alive (I6). Because all individuals soon descend from a single
  founder, the families can also be re-founded every $N$ generations;
- the best and mean training fitness per generation, for the curves of Task 6.

**Statistics.** With 5 seeds per condition, conditions are compared with
medians and inter-quartile ranges, and with a Mann–Whitney U test on M1 at the
end of the run ($\alpha = 0.05$). With 5 runs per side the test can only detect
large differences, so a non-significant result will be reported as "no clear
difference", not as "no difference".

### Compute budget

Measured with the C++ simulator (compiled with optimisations, on one core of a
modest machine): about 8 ms (A), 13 ms (B) and 18 ms (C) per 60 s episode.
One run of $50 \times 5 \times 150 = 37\,500$ episodes therefore takes about
8 minutes for B on one core. The whole plan (about 50 runs) is about 7 hours
on one core, and well under an hour when the individuals of a generation are
evaluated in parallel on a multi-core machine. The plan is therefore feasible,
provided the runs use the Release build (a Debug build is many times slower).

**Measured:** on the team PC (Release build, all cores), about 1.3 to 1.4
minutes per run of 150 generations, for A, B and C alike. The 75 runs of E1–E5
took about 2 hours in total (one condition, A with truncation, was run on a
slower 2-core machine, about 5 minutes per run).

## 4.7 What these results changed

All the conditions reached the same plateau (13 to 26 % of the buckets out),
every run ended in stage S3 because the stage changes were forced, and the
search skill was lost after S1. The operators are therefore not the main
limit: the fitness is. It was revised (Section 3.10, version 2), and the next
runs use the choices above: tournament $k = 3$, block crossover with R1 and R2,
in the three architectures (configurations `F2_A`, `F2_B`, `F2_C`).

> **TODO (team, after the F2 runs):** results with fitness version 2.

## 4.6 Options set aside for now

- **Roulette-wheel selection:** not defined for negative fitness values,
  sensitive to the scale of the fitness (Section 4.2).
- **Rank-based selection:** close to a tournament, with more to tune.
- **$(\mu, \lambda)$ and $(\mu + \lambda)$ replacement, steady-state,
  crowding** (Section 4.3).
- **Arithmetic, blend and one-point crossover** (Section 4.4).
- **Aligning the hidden neurons of the two parents before crossover:** a
  direct answer to competing conventions, but it needs a measure of similarity
  between neurons. NEAT (Stanley and Miikkulainen, 2002) solves the same
  problem with historical markings; evolving the topology is an optional
  extension of the task sheet.
- **Exchanging a hidden neuron with its outgoing weights** (its weight in
  $y_L$ and $y_R$, and in C its column of recurrent weights): a more complete
  unit than the incoming block, since the wheels were tuned to the hidden
  neurons of their own parent. To be considered if block crossover gives
  disappointing results.

> **TODO (team):** update at the end of the project.

## References

- A. E. Eiben, J. E. Smith (2015). *Introduction to Evolutionary Computing*,
  2nd ed. Springer. (Chapters on selection and on variation operators.)
- D. E. Goldberg, K. Deb (1991). A comparative analysis of selection schemes
  used in genetic algorithms. *Foundations of Genetic Algorithms 1*, 69–93.
- Y. Jin, J. Branke (2005). Evolutionary optimization in uncertain
  environments — a survey. *IEEE Transactions on Evolutionary Computation*,
  9(3), 303–317.
- D. J. Montana, L. Davis (1989). Training feedforward neural networks using
  genetic algorithms. *Proceedings of IJCAI-89*, 762–767.
- S. Nolfi, D. Floreano (2000). *Evolutionary Robotics: The Biology,
  Intelligence, and Technology of Self-Organizing Machines.* MIT Press.
- J. D. Schaffer, D. Whitley, L. J. Eshelman (1992). Combinations of genetic
  algorithms and neural networks: a survey of the state of the art.
  *COGANN-92*, IEEE, 1–37.
- K. O. Stanley, R. Miikkulainen (2002). Evolving neural networks through
  augmenting topologies. *Evolutionary Computation*, 10(2), 99–127.
