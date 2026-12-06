# 2. Genotype and genotype-to-phenotype mapping (Task 1)

> **Draft for the report.** Text and figures prepared with an AI assistant
> (Claude) from the team's decisions; to be reviewed, completed (TODO boxes)
> and declared in the AI-use section.

## 2.1 Approach

We treat the choice of controller architecture as an **empirical question**.
Instead of fixing one network a priori, we start from the simplest network
that could plausibly solve the task and only add complexity when the results
show it is needed. Concretely, we evolve and compare three architectures of
increasing complexity (A, B and C, Section 2.2) under the same evaluation
budget. Each step adds exactly one feature (a hidden layer, then memory), so
that a difference in performance can be attributed to that feature.

Options that are more complex (two hidden layers, evolving the topology with
NEAT) are **set aside for now, not rejected**. They will be considered only if
the three architectures below turn out to be insufficient (Section 2.8).

I am currently learning and experimenting, so I am curious to see how each of
these networks will turn out. I expect Architecture A, with neither a hidden
layer nor memory, to surprise me: I am curious whether it can produce at least
a minimal result. I am also looking forward to seeing the difference made by
the hidden layer.

While preparing this section, I went through the different ways of giving a
network memory with the help of an AI assistant (Claude): a fully recurrent
hidden layer (Elman), self-recurrent neurons that only keep their own previous
state, feeding back the previous outputs (Jordan), neurons with a time constant
(CTRNN) and gated memories (LSTM, GRU). To keep the scope under control,
Architecture C uses only one of them, the standard Elman recurrence.

I am deliberately confining myself to a strictly minimal set of architectures,
because I first want to finish the required work on time and do it properly.
Once these three have been tried, I plan to tweak them in smaller details, to
test the other memory systems, and to try some more out-of-the-box solutions,
as I am really curious to see all of them in action.

## 2.2 Network architectures

All three networks share the same interface with the simulator
(Figure 2.1 shows where each sensor sits on the robot):

- **11 inputs**, all in [0, 1], read at every control step ($dt = 0.05$ s):
  - $x_0 \dots x_7$: the 8 IR proximity sensors (at +15°, +45°, +90°, +150°,
    −150°, −90°, −45°, −15°; 0° = ahead, positive = left);
  - $x_8, x_9$: the front-left and front-right light sensors;
  - $x_{10}$: the bucket camera (one front camera, 35° field of view, 0.5 m range).
- **2 outputs** $y_L, y_R \in [-1, 1]$: the left and right wheel commands.
  The simulator turns a command into a wheel speed $y \cdot v_{max}$ (plus
  motor noise). We use $\tanh$ on the outputs because its range is exactly
  [−1, 1], so no further scaling is needed.
- **One bias per neuron** (the usual convention): each neuron has its own
  threshold. In particular, the bias of each output sets the default speed of
  that wheel when no sensor detects anything.

![The robot and its sensors](figures/robot_sensors.png)
*Figure 2.1: the robot seen from above, at true scale, with the input index
($x_0 \dots x_{10}$) of every sensor. Sensor colours are the same in all the
figures: red = IR, amber = light, blue = camera.*

With $n_{in} = 11$, $n_{out} = 2$ and $H$ hidden neurons:

| | Architecture | Equations | Genotype length $G$ |
|---|---|---|---|
| **A** | inputs → outputs (no hidden layer) | $y = \tanh(W_{out}\,x + b_{out})$ | $n_{out}(n_{in}+1) = 24$ |
| **B** | inputs → $H$ hidden → outputs | $h = \tanh(W_{in}\,x + b_h)$, $y = \tanh(W_{out}\,h + b_{out})$ | $H(n_{in}+1) + n_{out}(H+1) = 128$ |
| **C** | B with a recurrent hidden layer (Elman) | $h_t = \tanh(W_{in}\,x_t + W_{rec}\,h_{t-1} + b_h)$, $y_t = \tanh(W_{out}\,h_t + b_{out})$ | $H(n_{in}+1) + H^2 + n_{out}(H+1) = 209$ |

(values for $H = 9$)

**Architecture A** is the baseline: a purely reactive mapping from sensors to
wheels, in the spirit of Braitenberg vehicles. It tests whether the task can
be solved without any internal processing.

**Architecture B** adds one hidden layer of $H = 9$ neurons. There is no
universally correct size for a hidden layer. We used a common rule of thumb
(Heaton): about 2/3 of the input size plus the output size,
$\tfrac{2}{3} \cdot 11 + 2 \approx 9$. This value also satisfies the other two
usual rules (between the input and output sizes; less than twice the input
size). One hidden layer is sufficient in principle to approximate any
continuous function (universal approximation theorem, Cybenko 1989). $H = 9$
is a starting point, not an optimum; it may be revisited during tuning
(Task 5).

**Architecture C** keeps exactly the same size as B ($H = 9$) and adds
**memory**: the hidden layer at step $t$ also receives its own state from step
$t-1$, weighted by $W_{rec}$ (an Elman network; the copy of $h_{t-1}$ is often
drawn as "context units", see Figure 2.7). Keeping $H$ identical means that
the only difference between B and C is the memory, so the comparison isolates
its effect.

## 2.3 Does the task need memory?

A network without memory is reactive: identical sensor values always produce
identical wheel commands. We expect several situations where this is a
limitation:

- **Losing the bucket from view.** Our bucket sensor returns a single value:
  it tells how close a bucket is, not whether it is to the left or to the
  right. When the robot turns and the bucket leaves the 35° field of view, the
  camera drops to 0, and a reactive controller cannot know on which side the
  bucket was. With memory, the hidden state can keep a trace of "I was turning
  left when I lost it".
- **Knowing that a bucket is being pushed**, even when it is too close or
  slightly off-axis to be seen clearly.
- **Keeping a heading** relative to the light (and therefore to the gaps)
  after the light has left the sensors' field, as suggested in the task sheet.

The cost of memory is $H^2 = 81$ additional genes (a larger search space), and
a behaviour that is harder to analyse, since the output depends on the history
and not only on the current input. The hidden state is reset to $h_0 = 0$ at
the start of every episode.

Whether memory is actually needed is therefore tested, not assumed: if C
performs better than B for the same evaluation budget, the improvement can be
attributed to memory.

## 2.4 Genotype

The genotype is a **vector of $G$ real numbers** (direct encoding: one gene
per weight or bias), with $G$ given in Section 2.2.

- **Initialisation:** each gene is drawn uniformly in $[-1, 1]$.
- **Bounds:** genes are kept in $[-5, 5]$ (a mutated value outside the range
  is clipped to the bound). This range is used in the evolutionary robotics
  literature, e.g. in a study evolving a recurrent controller with 10 hidden
  neurons and 171 parameters (arXiv:1710.07913).

**Why these values.** Each neuron computes $\tanh(\sum_i w_i x_i + b)$, and
$\tanh$ saturates beyond about ±3.

- If the weights can grow very large, neurons stay saturated. The robot then
  acts in an all-or-nothing way and, more importantly, a mutation no longer
  changes the output (moving the sum from 40 to 38 still gives 1). The fitness
  landscape becomes flat and evolution loses its direction.
- If the weights are too small, the outputs stay close to 0. The robot barely
  moves and evolution wastes generations growing the weights.
- The bounds also fix the size of the search space, and the mutation step
  size σ (Task 4) is chosen relative to them.

## 2.5 From genotype to working controller

Decoding is done once per individual, before its evaluation:

1. Check that the genotype has the expected length $G$ for the architecture.
2. Read the genes in the order of Section 2.6 and fill the weight matrices and
   bias vectors: $W_{in}$ ($H \times 11$) and $b_h$; $W_{rec}$ ($H \times H$,
   architecture C only); $W_{out}$ ($2 \times H$, or $2 \times 11$ for A) and
   $b_{out}$.
3. Build the controller: a function called by the simulator at every step,
   which receives the 11 sensor values and returns the two wheel commands
   using the equations of Section 2.2. For architecture C it also stores
   $h_t$ for the next step, and resets it to 0 at the start of each episode.

The same decoded controller is used for all the episodes on which the
individual is evaluated (Task 2).

## 2.6 Gene order

The genes are grouped **neuron by neuron**: all the weights going *into* one
neuron are contiguous, followed by that neuron's bias.

1. For each hidden neuron $h_j$, $j = 1 \dots H$: its 11 input weights
   ($x_0 \dots x_{10}$), then its bias (block $h_j$, 12 genes).
2. Architecture C only, for each hidden neuron $h_j$: its $H$ recurrent
   weights from $h_1(t-1) \dots h_9(t-1)$ (block $r_j$, 9 genes).
3. For each output $y_L$, then $y_R$: its $H$ weights from the hidden neurons,
   then its bias (10 genes). In architecture A, it is the 11 input weights
   then the bias (12 genes).

| Architecture | Genes |
|---|---|
| A | 0–11: $y_L$ · 12–23: $y_R$ |
| B | 0–107: $h_1 \dots h_9$ · 108–117: $y_L$ · 118–127: $y_R$ |
| C | 0–107: $h_1 \dots h_9$ · 108–188: $r_1 \dots r_9$ · 189–198: $y_L$ · 199–208: $y_R$ |

**Colour code used in Figures 2.2 to 2.10.** The colour of a gene says where
the weight goes: purple = into a hidden neuron, pink = recurrent weight
(memory), teal = into a wheel. The bias of each block is its last gene, drawn
hatched in the genome and as a dashed line in the network. Input neurons keep
the sensor colours of Figure 2.1 (red = IR, amber = light, blue = camera), and
grey lines are connections that exist but are not highlighted. In the block
figures, the coloured strip under each gene shows what feeds that weight.

For each architecture, the first figure shows the network and the whole
genotype; the following figures show the content of each type of block it
contains, gene by gene.

### Architecture A

![Gene order, architecture A](figures/gene_order_A.png)
*Figure 2.2: architecture A. Top: the network, with the genes of block $y_L$
highlighted. Bottom: the genotype (24 genes).*

![Block y_k of architecture A](figures/block_wheel_from_inputs.png)
*Figure 2.3: content of a wheel block in architecture A: the 11 weights coming
directly from the inputs, then the bias. Blocks $y_L$ (genes 0–11) and $y_R$
(genes 12–23) have this layout.*

### Architecture B

![Gene order, architecture B](figures/gene_order_B.png)
*Figure 2.4: architecture B. Top: the network, with the genes going into $h_1$
and into $y_L$ highlighted. Bottom: the genotype (128 genes).*

![Block h_j](figures/block_hidden.png)
*Figure 2.5: content of a hidden-neuron block. Blocks $h_1 \dots h_9$
(genes 0–107) have this layout.*

![Block y_k of architectures B and C](figures/block_wheel_from_hidden.png)
*Figure 2.6: content of a wheel block in architecture B: the 9 weights coming
from the hidden neurons, then the bias. Blocks $y_L$ (genes 108–117) and $y_R$
(genes 118–127) have this layout.*

### Architecture C

![Gene order, architecture C](figures/gene_order_C.png)
*Figure 2.7: architecture C. The memory is drawn as context units (copy of
the hidden layer at the previous step) feeding the hidden layer. Bottom: the
genotype (209 genes).*

![Block h_j](figures/block_hidden.png)
*Figure 2.8: content of a hidden-neuron block, same as in architecture B
(Figure 2.5). Blocks $h_1 \dots h_9$: genes 0–107.*

![Block r_j](figures/block_recurrent.png)
*Figure 2.9: content of a recurrent block: the 9 weights coming from the
hidden layer at the previous step (no bias: the bias of $h_j$ is already in
block $h_j$). Blocks $r_1 \dots r_9$: genes 108–188.*

![Block y_k of architectures B and C](figures/block_wheel_from_hidden.png)
*Figure 2.10: content of a wheel block, same as in architecture B
(Figure 2.6). Blocks $y_L$ and $y_R$: genes 189–198 and 199–208.*

**Why this order.** The order has no effect on the behaviour of the network
(the same weights give the same robot), on per-gene Gaussian mutation or on
uniform crossover. It matters for **one-point or two-point crossover**, where
neighbouring genes are inherited together. Grouping the genes neuron by neuron
means that such a crossover tends to pass whole neurons from a parent to the
child instead of cutting them in half. This link is discussed further in
Task 3 (crossover and the competing conventions problem).

### My hypotheses on crossover, before the experiments

> These are my intuitions before running any experiment. They are written
> down on purpose, to be confronted with the results of the crossover
> experiment in Task 3.

**Architecture A.** The genotype only contains two blocks, one per wheel, so
I do not think exchanging them really makes sense. I expect the two wheel
blocks to evolve in a fairly similar way. If two parents have very different
ways of reacting and the child takes the block of one wheel from each of them,
I expect the result to be catastrophic: each wheel would follow a different
strategy.

**Architecture B.** Exchanging hidden-neuron blocks could be interesting,
because one parent may have a better hidden layer than the other. However, I
expect the hidden neurons to specialise in some kind of sub-task. If the two
parents do not give the same role to the same hidden neuron, an exchange can
make the child lose roles or gain new ones, so what happens is harder to
predict. It will depend on whether the beginning of the evolution creates
solutions that are distinct but similar: solutions that do the same thing
with a different internal organisation. For example, in a first family of
solutions, $h_1$ and $h_2$ each have their own role, while in a second family,
$h_1$ does what $h_2$ does in the first family, and the other way round.
Crossing an individual of the first family with one of the second family would
then gain or lose roles, and could produce redundant hidden neurons.

**Architecture C.** The same as B, with the memory on top of it. I admit that
what happens here is even less clear to me.

> **TODO (team, after Task 3):** compare these hypotheses with the results of
> the experiment with and without crossover. Which ones were confirmed, which
> ones were not, and why?

## 2.7 Search space and suitability for the operators

- **Size:** a bounded continuous space of dimension 24 (A), 128 (B) or 209 (C),
  i.e. $[-5, 5]^G$. Larger networks can represent more behaviours but have to
  be searched with the same evaluation budget, so they may improve more slowly
  in the first generations. This trade-off is one of the things the comparison
  measures.
- **Operators:** a real-valued direct encoding is the natural match for
  Gaussian mutation (Task 4): a small perturbation of a gene is a small change
  of one weight, which usually means a small change of behaviour. Crossover is
  discussed in Task 3.
- **Representing the needed behaviour:** A can express reactive behaviours
  (avoid walls, turn towards the light or a bucket); B can combine sensors
  non-linearly (e.g. "bucket in view AND wall close"); C can additionally use
  the recent past (Section 2.3).

## 2.8 Options set aside for now

These options are not rejected; they are kept for later if the results show
that they are needed.

- **Two or more hidden layers:** one hidden layer is sufficient in theory
  (Section 2.2). A second layer will only be tried if B and C clearly
  underperform.
- **Evolving the topology (e.g. NEAT, Stanley & Miikkulainen 2002):** NEAT
  evolves the structure of the network together with the weights. It is more
  complex to implement and to analyse; we first want a working fixed
  architecture to compare against. It is a candidate for the optional bonus
  ("fixed architecture vs evolved topology").
- **Binary encoding of the weights:** a real-valued encoding fits Gaussian
  mutation directly, while flipping one bit of a binary code can cause a
  large jump in the weight value.
- **Evolving the shape of the pushing plate together with the weights**
  (morphology-control co-evolution): discussed by the team, set aside to
  first focus on evolving the controller alone.

- **Other memory systems** (self-recurrent neurons, feedback of the previous
  outputs as in Jordan networks, neurons with a time constant as in CTRNNs,
  gated memories such as LSTM or GRU): reviewed while preparing this section
  (Section 2.1); Architecture C uses the standard Elman recurrence to keep the
  scope under control. The others are planned once the required work is done.

## References

- R. D. Beer (1995). On the dynamics of small continuous-time recurrent neural
  networks. *Adaptive Behavior*, 3(4), 469–509.
- G. Cybenko (1989). Approximation by superpositions of a sigmoidal function.
  *Mathematics of Control, Signals and Systems*, 2, 303–314.
- J. L. Elman (1990). Finding structure in time. *Cognitive Science*, 14(2),
  179–211.
- J. Heaton (2017). The number of hidden layers. Heaton Research.
  https://www.heatonresearch.com/2017/06/01/hidden-layers.html
- S. Hochreiter, J. Schmidhuber (1997). Long short-term memory. *Neural
  Computation*, 9(8), 1735–1780.
- M. I. Jordan (1986). Serial order: a parallel distributed processing
  approach. ICS Report 8604, University of California, San Diego.
- S. Li, W. Li, C. Cook, C. Zhu, Y. Gao (2018). Independently recurrent neural
  network (IndRNN): building a longer and deeper RNN. *CVPR*.
- K. O. Stanley, R. Miikkulainen (2002). Evolving neural networks through
  augmenting topologies. *Evolutionary Computation*, 10(2), 99–127.
- *Moderate Environmental Variation Promotes the Evolution of Robust
  Solutions*. arXiv:1710.07913. https://arxiv.org/pdf/1710.07913
