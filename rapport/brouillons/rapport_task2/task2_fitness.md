# 3. Fitness function (Task 2)

> **Draft for the report.** Text and figures prepared with an AI assistant
> (Claude) from the team's decisions; to be reviewed, completed (TODO boxes)
> and declared in the AI-use section.

## 3.1 Approach

The objective of the task is the number of buckets pushed out of the arena.
Using only this objective as fitness raises a **bootstrap problem**: a robot
controlled by a random network almost never pushes a bucket out, so almost
every individual of the first generations gets the same score (0). Selection
then has no direction and evolution behaves like a random search. The task
sheet itself warns: *"Expect early generations to push almost nothing out;
shaping terms in the fitness function are usually necessary."*

We therefore use a **staged fitness** (incremental shaping): the behaviour is
built step by step, from the easiest sub-skill to the full task, and each
helping term is reduced and then removed once it has played its role. This
follows the idea of *robot shaping* (Dorigo and Colombetti, 1998) and of
*incremental evolution* (Gomez and Miikkulainen, 1997), where a complex
behaviour is reached through a sequence of easier tasks. The early stages reward
*behaviours* that we expect to be useful (finding, touching), while the last
stage rewards only the *result* on the buckets. Nolfi and Floreano (2000)
discuss this trade-off: behavioural terms help evolution start but impose the
designer's strategy, so they are removed once the robot can be rewarded on
the result alone.

Two principles guide the design:

1. **The real objective is always present, and always worth the most.**
   Pushing buckets out is rewarded in every stage with the largest weight, so
   that an individual that already solves the task is never penalised by the
   current stage.
2. **The rules of the task are constraints that never change.** The robot
   must stay inside the arena, and should avoid scraping the walls, in every
   stage. Evolution is guided by the stages, but always inside these limits.

> **TODO (team):** a few words in your own voice on why you chose a staged
> fitness (e.g. the bootstrap problem you expect, the link with how a human
> would teach the task step by step).

## 3.2 Measured quantities

For one episode with $N$ buckets, every quantity below lies in $[0, 1]$, and
is **normalised by $N$** where it counts buckets, so that episodes with 3 and 7
buckets are comparable (as required by the task sheet).

| Term | Definition | Why it cannot be inflated |
|---|---|---|
| $g_{explore}$ | fraction of the arena visited by the robot (cells of a 10 × 10 grid of 20 cm cells that its centre has entered) | turning on the spot or driving in a small circle only visits a few cells |
| $g_{find}$ | number of **distinct** buckets that have been in the camera's field of view at least once, divided by $N$ | each bucket counts once: losing a bucket and finding it again earns nothing |
| $g_{touch}$ | number of **distinct** buckets touched by the robot (body or plate) at least once, divided by $N$ | each bucket counts once: touching, backing off and touching again earns nothing |
| $g_{prog}$ | $\frac{1}{N} \sum_{i \text{ still inside}} \max\left(0, \frac{d_i^0 - d_i^{end}}{d_i^0}\right)$, where $d_i$ is the distance of bucket $i$ to the nearest gap at the start and at the end of the episode | measured between the start and the end only: pushing a bucket forward and back earns nothing |
| $g_{out}$ | number of buckets out, divided by $N$ | this is the objective itself |
| $g_{wall}$ | fraction of the episode spent in contact with a wall (body or plate) | used as a penalty only |

**Why "distinct buckets" and "start to end":** any term that counts a
repeatable event of the robot (each detection, each contact) can be inflated
by repeating the event, for example by losing and finding a bucket again in a
loop. Every rewarding term is therefore either counted **once per bucket**, or
measured on the **final state** of the buckets (Section 3.6).

**Why exploration is measured as area covered, and not as movement:**
rewarding the distance travelled is a classic exploit (named in the task
sheet): the robot learns to drive fast in circles. The area covered can only
grow by actually travelling through the arena.

## 3.3 Constraints active in every stage

- **The robot must stay inside the arena** (task sheet). An episode where the
  robot leaves is stopped and gets the **worst possible score**,
  $f_{left} = -1$. It must be lower than any other score: otherwise, with the
  wall penalty, an episode spent against a wall could score below 0 and
  leaving the arena would become *more* attractive than staying inside.
- **Wall contact** is penalised with a small weight, $w_{wall}\, g_{wall}$.
  The weight stays small on purpose: pushing a bucket along a wall up to a gap
  can be a good strategy, and a large penalty would forbid it.

## 3.4 Stages and weights

> **Version 1.** This section and the next describe the first version of the
> staged fitness, used for all the experiments of Task 3 (E1 to E5). It was
> revised after these experiments: see Section 3.10 (version 2).

![Stages of the fitness](figures/fitness_stages.png)
*Figure 3.1: the five stages. Each arrow is passed when the criterion of
Section 3.5 is met. The constraints are the same in every stage.*

In each stage, the term of the current sub-skill has weight 1, the term of the
previous stage is kept at a reduced weight (0.3) so that the skill is not lost
abruptly, and older terms are removed. The objective $g_{out}$ keeps the weight
$w_{out} = 3$ in every stage, larger than the sum of all helping terms of any
stage (at most 2), so that **fully solving the task is always the best possible
score**.

| Stage | $w_{explore}$ | $w_{find}$ | $w_{touch}$ | $w_{prog}$ | $w_{out}$ |
|---|---|---|---|---|---|
| S1: explore and find buckets | 1 | 1 | 0 | 0 | 3 |
| S2: touch buckets | 0 | 0.3 | 1 | 0 | 3 |
| S3: push buckets towards a gap | 0 | 0 | 0.3 | 1 | 3 |
| S4: push buckets out | 0 | 0 | 0 | 0.3 | 3 |
| S5: real objective only | 0 | 0 | 0 | 0 | 3 |

![Weights of the fitness terms](figures/fitness_weights.png)
*Figure 3.2: weight of each term in each stage.*

**Episode fitness**, in stage $s$:

$$
f_{episode} =
\begin{cases}
-1 & \text{if the robot left the arena} \\
w_{out}\, g_{out} + w_{explore}^{(s)} g_{explore} + w_{find}^{(s)} g_{find} + w_{touch}^{(s)} g_{touch} + w_{prog}^{(s)} g_{prog} - w_{wall}\, g_{wall} & \text{otherwise}
\end{cases}
$$

with $w_{wall} = 0.05$ as a starting value.

> **Update:** these were starting values. After the first experiments, the
> stages and the weights were revised (Section 3.10).

## 3.5 When to move to the next stage

The stage changes automatically when **the best individual of the generation
reaches at least 80 % on the term of the current stage** (for example
$g_{find} \geq 0.8$ in S1), averaged over its evaluation episodes, **for 3
generations in a row**. A maximum number of generations per stage avoids
staying stuck forever in one stage. The threshold, the number of generations
and the maximum are parameters of the configuration file.

The criterion depends only on the population, the seeds and the parameters, so
a run is fully reproducible.

**Observed with version 1** (75 runs, Task 3): in every run, the stage changed
exactly at generations 60 and 120, i.e. always because of the maximum number of
generations, never because of the criterion. No run went beyond S3 in 150
generations. The 80 % threshold was too demanding (Section 3.10), and version 2
uses 50 %.

## 3.6 Exploits considered

| Possible exploit | How the fitness prevents it |
|---|---|
| Losing a bucket from view and finding it again, in a loop, to collect "find" rewards | each bucket counts once ($g_{find}$ counts distinct buckets) |
| Touching a bucket, backing off and touching it again, in a loop | each bucket counts once ($g_{touch}$ counts distinct buckets) |
| Turning on the spot, or driving fast in circles | movement and distance are never rewarded; exploration is the area covered, which a circle does not increase |
| Following the walls without ever touching a bucket | earns at most a little exploration in S1, and is penalised by $g_{wall}$ in every stage |
| Bringing buckets close to a gap without pushing them out | $w_{prog} \leq 1 < w_{out}$ and $g_{prog}$ is removed in S5 |
| Pushing a bucket forward and back to collect progress | progress is measured between the start and the end of the episode only |
| Leaving the arena (for example following a bucket through a gap) | the episode gets the worst score, $-1$ |
| Staying in a stage forever by never improving | maximum number of generations per stage |

The first two exploits were identified by the team while designing the
fitness. The task sheet also warns that *"fitness curves alone hide
exploits"*: the evolved robots will be watched regularly in the visual mode
to detect exploits that were not anticipated.

**Observed with version 1:** no exploit of the table above was seen, but a
weakness of the curriculum itself: once the search was no longer rewarded
(from S2 on), the robots lost it. They pushed one bucket out and then did not
find the others. Version 2 keeps rewarding the search (Section 3.10).

> **TODO (team):** add any other exploit you observe, and how you fixed it.

## 3.7 Randomness of the environment

Values used in all the experiments so far:

- each genotype is evaluated on **K = 5 episodes** (layouts drawn from
  seeds);
- within one generation, **all individuals are evaluated on the same K
  layouts** (a fair comparison), and the layouts are **renewed at every
  generation**, so that the robot cannot learn a fixed set of layouts by
  heart;
- the K episode scores are combined with the **mean**. The minimum would
  reward robustness more strongly but is very noisy; the median ignores one
  lucky or unlucky layout.

Sensor and motor noise come on top of the layout randomness: every episode
has its own noise seed.

> **TODO (team):** check K with the noise of the fitness (evaluate a few
> genotypes on many layouts) during the tuning of Task 5.

## 3.8 Consequence for the results

The fitness value changes meaning from one stage to the next (a score of 1
does not mean the same thing in S1 and in S5). Fitness curves therefore show
jumps at stage changes and cannot be read alone. In addition to the fitness,
**the percentage of buckets out is logged at every generation**, and this
task-level measure is the one used to compare runs and configurations
(Task 6).

## 3.9 Options set aside for now

- **A single fixed fitness (objective plus progress shaping, no stages):**
  simpler. It is a natural baseline to compare against the staged fitness, to
  show whether the stages are really useful.
- **Smoothly decreasing weights instead of discrete stages:** fewer abrupt
  changes, but harder to read and to justify.
- **Rewarding the time to completion:** useful to separate robots that push
  out the same number of buckets; to be considered once the robots reliably
  push buckets out.

> **TODO (team):** update at the end of the project.

## 3.10 Revision after the first experiments (fitness version 2)

### What the first experiments showed

Version 1 (Sections 3.4 and 3.5) was used for all the experiments of Task 3:
75 runs (15 conditions × 5 seeds, 150 generations, architectures A, B and C,
several selection and crossover operators). Four observations were the same in
every condition:

1. **The stage changes were always forced.** Every run changed stage exactly
   at generations 60 and 120, the maximum per stage: the criterion (80 % for 3
   generations in a row) was never met. In S1 (architecture B, tournament), the
   best individual saw at most 71 to 85 % of the buckets, but saw at least
   50 % of them in 20 to 56 of the 60 generations of S1.
2. **The search was forgotten.** Once $g_{find}$ was no longer rewarded (0.3 in
   S2, 0 in S3), the share of buckets seen by the best individual fell from up
   to 0.85 in S1 to 0.46 to 0.56 at the end of the runs.
3. **No run went beyond S3**: S4 and S5, the stages that reward the result
   only, were never reached in 150 generations.
4. **Every condition reached the same plateau**, 13 to 26 % of the buckets
   pushed out on the validation layouts, whatever the operators (Section 4.4).

Watching the best robots in the visual mode, the team saw that they typically
push one bucket out, and then fail to find the others.

### Team diagnosis

> The robot has no way to see the buckets from far away (the camera sees
> 0.5 m in a 2 m arena), so it must evolve a search strategy, and this is hard.
> In version 1, searching is only rewarded in the first stage and then
> dropped, so evolution forgets it. Touching the buckets does not need a stage
> of its own: the robots started to push buckets out while in S2, because the
> objective is rewarded in every stage. What should be valued more is
> discovering new areas of the arena and finding several buckets; then pushing
> them out. A stage should be left only once at least half of the buckets are
> found, then pushed out.

Since the choice of operators made little difference (Task 3), the fitness is
the main lever. The camera range was deliberately **not** changed, so that only
one thing changes at a time; it remains a candidate for a later experiment.

### Version 2

The two principles of Section 3.1 are kept (the objective is always present
and worth the most; the constraints never change). The curriculum now has
**three stages**:

| Stage | $w_{explore}$ | $w_{find}$ | $w_{touch}$ | $w_{prog}$ | $w_{out}$ | Leave when the best individual has, 3 generations in a row |
|---|---|---|---|---|---|---|
| S1: discover (explore, find buckets) | 1.5 | 1 | 0 | 0 | 3 | $g_{find} \geq 0.5$ |
| S2: collect (push out, keep searching) | 0.5 | 1 | 0 | 0 | 3 | $g_{out} \geq 0.5$ |
| S3: objective | 0 | 0.3 | 0 | 0 | 3 | (last stage) |

![Weights of the fitness terms, version 2](figures/fitness_weights_v2.png)
*Figure 3.3: weight of each term in each stage, version 2.*

- **Discovering new areas is valued more**: $w_{explore} = 1.5$ in S1 (1 in
  version 1). The best individuals covered about 26 % of the arena on average
  (at most 46 %), so with 1.5 exploration weighs about as much as finding
  buckets. It is kept at 0.5 in S2, so that the robot keeps moving to new areas
  while collecting.
- **Finding several buckets is rewarded in every stage**: full weight in S1
  and S2, and a small weight (0.3) in the last stage, so that the search is not
  forgotten as in version 1. The last stage is therefore not the pure objective
  any more: a small shaping term is kept on purpose. A last stage with the
  objective only is set aside for now.
- **Touching and progress towards a gap are no longer rewarded.** They are
  still measured and logged.
- **Leaving a stage** needs at least half of the buckets found (S1), then
  pushed out (S2): threshold 0.5 instead of 0.8, still for 3 generations in a
  row. The maximum is 50 generations per stage, so the last stage is reached at
  the latest at generation 100 of 150.
- **The objective still dominates**: the helping weights sum to at most 2.5,
  less than $w_{out} = 3$.

**Exploits.** A robot that explores and looks at every bucket without pushing
any gets at most about $1.5 \times 0.5 + 1 \approx 1.75$ in S1: more than
pushing one bucket out of five (0.6), which is what S1 wants, but less than
pushing them all out (3). In S2 and S3, looking without pushing is worth at
most 1.25 and 0.3. The exploits of Section 3.6 are still covered (each bucket
counts once, exploration is the area covered and not the distance).

> **TODO (team, after the F2 runs):** stage changes with version 2, is the
> search still there at the end of the runs, % of buckets out compared with
> version 1 (results\F2_ABC.png, results\F2_v1_vs_v2.png).

## References

- M. Dorigo, M. Colombetti (1998). *Robot Shaping: An Experiment in Behavior
  Engineering.* MIT Press.
- F. Gomez, R. Miikkulainen (1997). Incremental evolution of complex general
  behavior. *Adaptive Behavior*, 5(3–4), 317–342.
- S. Nolfi, D. Floreano (2000). *Evolutionary Robotics: The Biology,
  Intelligence, and Technology of Self-Organizing Machines.* MIT Press.
