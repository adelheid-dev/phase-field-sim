# Modelo matemático e métodos numéricos

Este documento descreve **exatamente** o que o código implementa
(`src/core/PhaseField.cpp`, `src/core/Integrator.cpp`, `src/sim/SimulationEngine.cpp`).
Os valores numéricos foram medidos com o código deste repositório. Quando um teste é
indicado entre parênteses, a propriedade é verificada automaticamente pelo CTest; os demais
são medições pontuais, reprodutíveis com os parâmetros informados.

> **O que o simulador é, e o que não é.**
> O campo complexo $\Psi(\mathbf r, t)$ é **prescrito analiticamente**: nenhuma equação
> de evolução do campo (Schrödinger, Gross–Pitaevskii, Allen–Cahn, Cahn–Hilliard…) é
> resolvida. O que evolui numericamente são **partículas traçadoras passivas**, que seguem
> a velocidade derivada da fase de $\Psi$. "Campo de fase" aqui significa a fase $\varphi$
> de uma função de onda, e não o *phase-field method* da ciência dos materiais.

---

## 1. O campo $\Psi$

Em coordenadas cilíndricas $(\rho, \theta, z)$, com $\rho = \sqrt{x^2+y^2}$ e
$\theta = \operatorname{atan2}(y, x)$:

$$
\Psi(\mathbf r, t) = A(\rho, z)\, e^{i\varphi(\mathbf r, t)}
$$

### 1.1 Amplitude (`CirculatingPhaseField::amplitude`)

Para carga topológica $m \neq 0$:

$$
A(\rho, z) = A_0 \left(\frac{\rho}{\rho_0}\right)^{|m|}
\exp\!\left[\frac{|m|}{2}\left(1 - \frac{\rho^2}{\rho_0^2}\right)\right]
\exp\!\left(-\frac{z^2}{2L_z^2}\right)
$$

e para $m = 0$, $A = A_0\, e^{-\rho^2/(2\rho_0^2)}\, e^{-z^2/(2L_z^2)}$.

- O fator radial vale exatamente 1 em $\rho = \rho_0$ (máximo de $s^{|m|}e^{|m|(1-s^2)/2}$
  em $s = 1$), então a densidade máxima é $n_{\max} = A_0^2$ (`peakDensity()`).
- $A \propto \rho^{|m|}$ perto do eixo: a densidade se anula no núcleo do vórtice.
- Densidade: $n = |\Psi|^2 = A^2$ (independe de $t$).

### 1.2 Fase (`CirculatingPhaseField::unwrappedPhase`)

$$
\varphi(\mathbf r, t) = m\,\theta + k_z z + \varepsilon \sin\psi,
\qquad
\psi = k_r \rho + n\,\theta - \omega t
$$

| termo | significado |
|---|---|
| $m\theta$ | vórtice de carga $m$ (a fase dá $m$ voltas de $2\pi$ em torno do eixo) |
| $k_z z$ | torção helicoidal: componente axial constante da velocidade |
| $\varepsilon\sin\psi$ | onda espiral de $n$ braços girando com frequência $\omega$ |

Com $m$ e $n$ inteiros, $e^{i\varphi}$ é contínua (univalente) fora do eixo.

### 1.3 Gradiente da fase (`phaseGradient`, analítico)

$$
\nabla\varphi =
\underbrace{\varepsilon k_r \cos\psi}_{\partial_\rho\varphi}\;\hat{\boldsymbol\rho}
+ \underbrace{\frac{m + \varepsilon n \cos\psi}{\rho}}_{\rho^{-1}\partial_\theta\varphi}\;\hat{\boldsymbol\theta}
+ k_z\,\hat{\mathbf z},
\qquad
\hat{\boldsymbol\rho} = (\cos\theta, \sin\theta, 0),\;
\hat{\boldsymbol\theta} = (-\sin\theta, \cos\theta, 0)
$$

- O gradiente é calculado em forma fechada, e não por diferenças finitas, o que evita
  cortes de ramo de $\arg\Psi \in (-\pi, \pi]$.
- No eixo ($\rho < 10^{-12}$) a direção azimutal é indefinida; o código retorna
  $(0, 0, k_z)$. Para $m \neq 0$ a densidade ali é nula, então a corrente também é.
- **Verificação** (`test_phase_field`): cada componente coincide, com tolerância $10^{-6}$,
  com a diferença central
  $\partial_x\varphi \approx \arg\!\big[\Psi(\mathbf r + h\hat x)/\Psi(\mathbf r - h\hat x)\big]/2h$,
  $h = 10^{-5}$, que é imune a cortes de ramo.

### 1.4 Corrente e velocidade

Corrente de probabilidade (forma de Madelung, com $\Psi = A e^{i\varphi}$, $A \ge 0$):

$$
\mathbf J = \frac{\hbar}{M}\,\operatorname{Im}(\Psi^*\nabla\Psi) = \frac{\hbar}{M}\, n\, \nabla\varphi
$$

Velocidade usada para advectar as partículas (`PhaseField::velocity`):

$$
\mathbf v = \frac{\mathbf J}{n + \delta},
\qquad
\delta = f_\delta\, n_{\max}\quad(f_\delta = \texttt{regularizationFraction} = 0{,}02)
$$

Sem $\delta$, $\mathbf v = (\hbar/M)\nabla\varphi$ (velocidade superfluida), que diverge
como $m/\rho$ no eixo e fica indefinida onde $n = 0$. Com $\delta$:

$$
\frac{|\mathbf v|}{(\hbar/M)|\nabla\varphi|} = \frac{n}{n+\delta}
$$

Medido no campo padrão, em $z = 0$ e $t = 0$:

| $\rho$ | $n$ | fração $n/(n+\delta)$ |
|---|---|---|
| 0,2 (núcleo) | $1{,}1\cdot10^{-2}$ | 0,35 |
| 0,5 | 0,28 | 0,93 |
| 1,0 (anel) | 1,00 | 0,98 |
| 2,0 | $4{,}0\cdot10^{-2}$ | 0,66 |
| 3,0 | $9\cdot10^{-6}$ | ≈ 0 |

A regularização é uma **escolha numérica**, não física: ela suaviza o núcleo e a borda,
onde $|\nabla\varphi|$ é grande mas há pouca matéria.

---

## 2. Dinâmica das partículas

Cada traçador obedece à EDO

$$
\frac{d\mathbf x}{dt} = \mathbf v(\mathbf x, t)
$$

integrada com passo fixo $\Delta t$ e tempo $t_n = n\,\Delta t$, calculado por
multiplicação e não por somas sucessivas, para evitar deriva de arredondamento.

### 2.1 Integradores (`Integrator`, padrão Strategy)

**Euler explícito** (1ª ordem):

$$
\mathbf x_{n+1} = \mathbf x_n + \Delta t\, \mathbf v(\mathbf x_n, t_n)
$$

**Runge–Kutta clássico de 4ª ordem (RK4):**

$$
\begin{aligned}
\mathbf k_1 &= \mathbf v(\mathbf x_n,\; t_n) \\
\mathbf k_2 &= \mathbf v(\mathbf x_n + \tfrac{\Delta t}{2}\mathbf k_1,\; t_n + \tfrac{\Delta t}{2}) \\
\mathbf k_3 &= \mathbf v(\mathbf x_n + \tfrac{\Delta t}{2}\mathbf k_2,\; t_n + \tfrac{\Delta t}{2}) \\
\mathbf k_4 &= \mathbf v(\mathbf x_n + \Delta t\,\mathbf k_3,\; t_n + \Delta t) \\
\mathbf x_{n+1} &= \mathbf x_n + \tfrac{\Delta t}{6}(\mathbf k_1 + 2\mathbf k_2 + 2\mathbf k_3 + \mathbf k_4)
\end{aligned}
$$

| | Euler | RK4 |
|---|---|---|
| avaliações de $\mathbf v$ por passo | 1 | 4 |
| erro local / global | $O(\Delta t^2)$ / $O(\Delta t)$ | $O(\Delta t^5)$ / $O(\Delta t^4)$ |
| ordem observada, rotação rígida (`test_integrator`) | 1,00 | 4,00 |
| ordem observada, **campo do simulador** | 0,92–0,99 (medida) | 4,05 (`test_phase_field`) |
| erro com $\Delta t = 0{,}01$ em $T = 2$, a partir de $(1, 0, 0{,}2)$ (`test_phase_field`) | $2{,}0\cdot10^{-1}$ | $8{,}6\cdot10^{-8}$ |

No campo deste simulador, Euler com $\Delta t = 0{,}01$ produz trajetórias visivelmente
erradas (erro de 0,2 numa escala $\rho_0 = 1$). O RK4 custa 4× mais avaliações por passo,
mas é cerca de seis ordens de grandeza mais preciso no mesmo $\Delta t$. Euler existe para
comparação didática.

**Passo de tempo.** Não há controle adaptativo. O máximo medido de $|\mathbf v|$ na região
de nascimento é ≈ 5,85 (perto de $\rho \approx 0{,}3$), então com $\Delta t = 0{,}01$ uma
partícula anda no máximo ≈ 0,06 por passo, pequeno frente a $\rho_0 = 1$. Valores de
$\Delta t$ muito maiores degradam a precisão perto do núcleo. Se a integração produzir
posição NaN ou infinita, a partícula reinicia e o evento é contado em
`SimulationStats::nonFiniteResets`; o executável avisa no fim da execução.

### 2.2 Condições iniciais e reinício (`SimulationEngine`)

- **Nascimento:** amostragem por rejeição com densidade proporcional a $|\Psi|^2$, dentro
  do cilindro $\rho \le R_s$, $|z| \le H_s$, com $R_s = 2{,}2$ e $H_s = 2{,}5$. Se nenhuma
  das 20 000 tentativas for aceita, usa-se o candidato de maior densidade.
- **Idades iniciais escalonadas:** uniformes em $[0, 0{,}8\,L]$, com tempo de vida $L$
  uniforme em $[4, 9]$, para que as partículas não reiniciem todas juntas.
- **Reinício** quando a idade passa de $L$, quando $n < 10^{-3}\,n_{\max}$, ou quando a
  partícula sai do cilindro de limites ($\rho > 3{,}5$ ou $|z| > 4$).
- **Opacidade de exibição:** `fade()` aplica um *smoothstep* nos primeiros e nos últimos
  15% da vida.
- **Reprodutibilidade:** o gerador `std::mt19937_64` usa uma semente fixa (`--seed`). A
  mesma semente gera o mesmo CSV (`test_simulation_engine`). Entre compiladores ou
  bibliotecas padrão diferentes, `std::uniform_real_distribution` pode gerar sequências
  diferentes.

### 2.3 Validação de entradas

Toda configuração é validada no construtor; entradas inválidas lançam
`std::invalid_argument` em vez de gerar NaN ou comportamento indefinido.

| regra | motivo |
|---|---|
| $\Delta t$, tempos de vida, raios e alturas finitos e $> 0$ | $\Delta t = \infty$ gerava $t = \infty$ no CSV; `uniform_real_distribution(a, b)` exige $a \le b$ e $b-a$ finito |
| `maxLifetime ≥ minLifetime` | mesma pré-condição |
| região de nascimento contida nos limites | senão as partículas nascidas fora são recicladas no 1º passo, distorcendo a amostragem $\propto|\Psi|^2$ |
| `minDensityFraction` ∈ [0, 1) | como $n \le n_{\max}$, um valor $\ge 1$ reiniciaria todas as partículas a cada passo |
| `peakDensity()` do campo finito e $> 0$ | a rejeição compara com ele (vale para qualquer `PhaseField`) |
| parâmetros do campo finitos; escalas $> 0$ | NaN/∞ em qualquer termo de $\varphi$ torna toda velocidade NaN |
| $m = 0$ exige $n = 0$ ou $\varepsilon = 0$ | com $m = 0$ há densidade no eixo, mas $\varepsilon\sin(n\theta)$ deixa a fase indefinida ali: $|\mathbf v| \approx 4\cdot10^5$ medido |
| CLI: inteiros só com dígitos; reais finitos | `" -1"` virava $2^{64}-1$; `std::stod` aceita `inf` e `nan` |

---

## 3. Saída e grandezas derivadas na visualização

**CSV de trilhas:** `particle_id,generation,point,t,x,y,z,density`, com uma linha por ponto
do `TrailBuffer` (buffer circular de capacidade fixa `--trail`, alocado uma única vez).
`t` é gravado com 15 dígitos significativos e as demais colunas com 8.

O visualizador web (`web/trails-csv.js`) valida o arquivo com uma gramática estrita.
Campos vazios, hexadecimais, NaN, infinitos, densidade negativa, `point` não contíguo,
tempo não crescente e mais de uma geração por partícula são recusados. A partir do
arquivo, ele deriva:

- **velocidade exibida:** diferença finita de 1ª ordem entre pontos consecutivos,
  $|\mathbf x_{k+1} - \mathbf x_k| / (t_{k+1} - t_k)$, isto é, a velocidade média no
  intervalo e não $|\mathbf v|$ do C++;
- **"fase (aprox.)":** $m\theta + k_z z$ com os valores padrão ($m = 2$, $k_z = 0{,}35$),
  **sem** o termo $\varepsilon\sin\psi$, porque o CSV não exporta a fase.

---

## 4. Limitações conhecidas

1. **Campo prescrito, sem dinâmica.** $\Psi$ não satisfaz nenhuma equação de onda. Em
   particular, a **equação de continuidade não vale**: $\partial_t n = 0$, mas
   $\nabla\cdot\mathbf J \neq 0$ quando $k_z \neq 0$ ou $\varepsilon \neq 0$ (por exemplo
   $\nabla\cdot\mathbf J \approx -2{,}06$ em $(1, 0, 0{,}5)$, $t = 0{,}4$). Só o vórtice
   puro ($k_z = \varepsilon = 0$) tem $\nabla\cdot\mathbf J = 0$, verificado em
   `test_phase_field`. Consequência: a densidade de traçadores **não** permanece
   proporcional a $|\Psi|^2$ ao longo do tempo; o reinício periódico é o que mantém a
   distribuição visual.
2. **Velocidade regularizada.** $\mathbf v = \mathbf J/(n+\delta)$ não é irrotacional,
   porque o fator $n/(n+\delta)$ varia no espaço, e subestima a velocidade no núcleo e
   na borda (tabela da seção 1.4).
3. **Traçadores passivos:** não interagem entre si e não alteram o campo.
4. **Passo fixo**, sem controle de erro adaptativo; execução em uma única thread.
5. **O CSV guarda só a janela final** de cada trilha (as últimas `--trail` posições), e
   não o histórico completo. Para séries temporais, use `--snapshots`.
6. **A visualização aproxima a fase e a velocidade** (seção 3).

---

## 5. Referências

- E. Madelung, "Quantentheorie in hydrodynamischer Form", *Zeitschrift für Physik* **40**,
  322–326 (1927). Origem da forma $\mathbf J = n\,(\hbar/M)\nabla\varphi$ e da analogia
  hidrodinâmica.
- D. J. Griffiths, D. F. Schroeter, *Introduction to Quantum Mechanics*, 3ª ed.,
  Cambridge University Press (2018). Corrente de probabilidade e equação de continuidade.
- C. J. Pethick, H. Smith, *Bose–Einstein Condensation in Dilute Gases*, 2ª ed.,
  Cambridge University Press (2008). Velocidade superfluida $(\hbar/M)\nabla\varphi$ e
  vórtices quantizados.
- R. J. Donnelly, *Quantized Vortices in Helium II*, Cambridge University Press (1991).
- E. Hairer, S. P. Nørsett, G. Wanner, *Solving Ordinary Differential Equations I:
  Nonstiff Problems*, 2ª ed., Springer (1993). Métodos de Runge–Kutta, ordem e erro.
- J. C. Butcher, *Numerical Methods for Ordinary Differential Equations*, 3ª ed., Wiley
  (2016).
