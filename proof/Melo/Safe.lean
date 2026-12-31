/- Safe.lean - The result.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Keep

/-! What the checker accepts is safe: `safe` is the result of all this. -/

namespace Melo

set_option linter.unusedVariables false

variable {t : Array Loan} {cs : Array Claim} {p : Program}

/-- The state is as the checker thinks. -/
structure Good (t : Array Loan) (k : Known) (live : Nat) (s : State) : Prop where
  inv : Inv t k.rows k.pool live s
  void : ∀ x q, s.void x q → (x, q) ∈ k.void

theorem void_kept {o : Op} {s s' : State} {k : Known} (a : Act o s s')
    (h : ∀ x q, s.void x q → (x, q) ∈ k.void) :
    ∀ x q, s'.void x q → (x, q) ∈ (o.after t k).void := by
  cases a with
  | void =>
    rintro x q (m | ⟨rfl, rfl⟩)
    · exact List.mem_cons_of_mem _ (h x q m)
    · exact List.mem_cons_self
  | fill =>
    intro y q ⟨m, n⟩
    refine List.mem_filter.2 ⟨h y q m, ?_⟩
    simp only [Bool.not_eq_true', Bool.eq_false_iff]
    intro z
    simp only [Bool.and_eq_true, beq_iff_eq, Bool.not_eq_true', List.contains_eq_mem,
      decide_eq_false_iff_not] at z
    exact n ⟨z.1.1, z.1.2, z.2⟩
  | _ => exact h

/-- Each operation that is done once. -/
theorem step {o : Op} {s s' : State} {k : Known} {live : Nat} (G : Good t k (o.before live) s)
    (f : o.fine t k live = true) (r : o.repeats = false) (a : Act o s s') :
    Good t (o.after t k) live s' := by
  refine ⟨?_, void_kept a G.void⟩
  have B := G.inv.base
  have V := G.inv.lives
  have wrap : ∀ {R P}, (Base t s' ∧ Lives R live s' ∧ ∀ i, ¬ s'.pool i) → Inv t R P live s' :=
    fun h => ⟨h.1, h.2.1, Pool.none h.2.2⟩
  cases o with
  | look => exact wrap (keep_look B V f a)
  | copy => exact wrap (keep_copy B V f a)
  | move => exact wrap (keep_move B V f a)
  | borrow => exact wrap (keep_borrow B V f a)
  | clear => exact wrap (keep_clear B V a)
  | hand =>
    obtain ⟨x, y, z⟩ := keep_hand B V f a
    exact ⟨x, y, z⟩
  | outer => cases r
  | give => cases r
  | need => cases a; exact wrap ⟨B.free, V.free, fun _ => id⟩
  | limit => cases a; exact wrap ⟨B.free, V.free.less fun _ m => (bit_with _ _ _).2 (.inl m), fun _ => id⟩
  | void =>
    cases a
    exact wrap ⟨⟨B.tree, B.old, B.bound, B.far, B.root, B.others, B.once, B.apart, B.kids⟩,
      ⟨V.good, V.labs⟩, fun _ => id⟩
  | fill =>
    cases a
    exact wrap ⟨⟨B.tree, B.old, B.bound, B.far, B.root, B.others, B.once, B.apart, B.kids⟩,
      ⟨V.good, V.labs⟩, fun _ => id⟩

/-- A local can be said to have more loans. -/
theorem more {R : Array Nat} {L P d v : Nat} {s : State} (I : Inv t R P L s) (f : d < R.size) :
    Inv t (join R d v) P L s := by
  refine ⟨I.base, ⟨I.lives.good, fun x q i j l hx hi hj h c => ?_⟩, I.pool⟩
  have := I.lives.labs x q i j l hx hi hj h c
  rw [row_join _ _ f]
  split
  · rename_i e
    subst e
    simp [this]
  · exact this

/-- What repeats can also be done no times. -/
theorem skip {o : Op} {s : State} {k : Known} {live : Nat} (G : Good t k (o.before live) s)
    (f : o.fine t k live = true) (r : o.repeats = true) : Good t (o.after t k) live s := by
  cases o with
  | outer d l =>
    simp only [Op.fine, Bool.and_eq_true, decide_eq_true_eq] at f
    exact ⟨more G.inv f.1, G.void⟩
  | give d =>
    simp only [Op.fine, decide_eq_true_eq] at f
    exact ⟨more G.inv f, G.void⟩
  | _ => cases r

theorem again {o : Op} {s s' : State} {k : Known} {live : Nat} (G : Good t (o.after t k) live s)
    (f : o.fine t k live = true) (r : o.repeats = true) (a : Act o s s') :
    Good t (o.after t k) live s' := by
  refine ⟨?_, ?_⟩
  · cases o with
    | outer d l =>
      simp only [Op.fine, Bool.and_eq_true, decide_eq_true_eq] at f
      have hd : (row ((Op.outer d l).after t k).rows d).testBit l = true := by
        simp only [Op.after]
        rw [row_join _ _ f.1]
        simp
      have hl : ∃ n, t[l]? = some n ∧ n.outer = true ∧ n.place.deref = none := by
        have f := f.2
        split at f
        · rename_i n e
          exact ⟨n, e, by simpa using f⟩
        · cases f
      obtain ⟨x, y, z⟩ := keep_outer G.inv hd hl a
      exact ⟨x, y, Pool.none z⟩
    | give d =>
      simp only [Op.fine, decide_eq_true_eq] at f
      refine keep_give G.inv (fun l h => ?_) a
      simp only [Op.after] at h ⊢
      rw [row_join _ _ f]
      simp [h]
    | _ => cases r
  · cases a <;> first | exact G.void | cases r

/-- The rest of the block fits, or its first operation repeats and was done already. -/
inductive Fits (t : Array Loan) (cs : Array Claim) (c : Config) : Prop
  | start {k live} : walk t cs c.next c.ops k = some live → Good t k live c.state → Fits t cs c
  | inside {o ops k live} : c.ops = o :: ops → o.repeats = true → o.fine t k live = true →
      walk t cs c.next ops (o.after t k) = some live → Good t (o.after t k) live c.state →
      Fits t cs c

theorem walk_cons {next o ops k live} (h : walk t cs next (o :: ops) k = some live) :
    ∃ l, walk t cs next ops (o.after t k) = some l ∧ o.fine t k l = true ∧ live = o.before l := by
  simp only [walk] at h
  split at h
  · rename_i l e
    split at h
    · rename_i f
      cases h
      exact ⟨l, e, f, rfl⟩
    · cases h
  · cases h

/-- The state fits the claim for a block that follows. -/
theorem enter {next k live s i} {b : Block} (ok : check p t cs = true)
    (h : walk t cs next [] k = some live) (G : Good t k live s) (m : i ∈ next)
    (hb : p[i]? = some b) : Fits t cs ⟨b.ops, b.next, s.free⟩ := by
  simp only [walk] at h
  split at h
  · rename_i al
    cases h
    have := List.all_eq_true.1 al i m
    split at this
    · rename_i c hc
      simp only [fits, Bool.and_eq_true] at this
      obtain ⟨f1, f2⟩ := this
      have lt : i < p.size := by
        rcases Nat.lt_or_ge i p.size with a | a
        · exact a
        · simp [a] at hb
      have cb := List.all_eq_true.1 ok i (by simpa using lt)
      simp only [hb, hc, checkBlock] at cb
      split at cb
      · rename_i l e
        refine .start e ⟨⟨G.inv.base.free, ⟨?_, ?_⟩, Pool.none fun _ => id⟩, ?_⟩
        · exact fun x q j u hx => G.inv.lives.good x q j u (lives_bit m hc (within_bit cb hx))
        · intro x q j u l' hx hj hu h2 h3
          have hx' := within_bit cb hx
          have z := G.inv.lives.labs x q j u l' (lives_bit m hc hx') hj hu h2 h3
          have sz : x < k.rows.size := by
            rcases Nat.lt_or_ge x k.rows.size with a | a
            · exact a
            · simp [row_out a] at z
          have w := List.all_eq_true.1 f1 x (by simpa using sz)
          simp only [hx', Bool.not_true, Bool.false_or] at w
          exact within_bit w z
        · intro x q h
          simpa using List.all_eq_true.1 f2 _ (G.void x q h)
      · cases cb
    · cases this
  · cases h

theorem fits_first {b : Block} (ok : check p t cs = true) (hb : p[0]? = some b) :
    Fits t cs ⟨b.ops, b.next, .first⟩ := by
  have lt : 0 < p.size := by
    rcases Nat.lt_or_ge 0 p.size with a | a
    · exact a
    · simp [a] at hb
  have cb := List.all_eq_true.1 ok 0 (by simpa using lt)
  simp only [hb] at cb
  split at cb
  · rename_i b' c e hc
    cases e
    simp only [checkBlock] at cb
    split at cb
    · rename_i l e
      refine .start e ⟨⟨?_, ?_, ?_⟩, ?_⟩
      · constructor <;> first | (intro _ h; cases h; done) | (intros; simp_all [State.first])
      · constructor <;> intros <;> simp_all [State.first]
      · exact Pool.none fun _ => id
      · exact fun _ _ h => h.elim
    · cases cb
  · cases cb

theorem fits_go {c d : Config} (ok : check p t cs = true) (F : Fits t cs c) (g : Go p c d) :
    Fits t cs d := by
  cases g with
  | @act o ops n s s' a =>
    cases F with
    | start w G =>
      obtain ⟨l, h1, h2, rfl⟩ := walk_cons w
      cases r : o.repeats
      · exact .start h1 (step G h2 r a)
      · exact .start h1 (again (skip G h2 r) h2 r a)
    | inside e r f w G =>
      cases e
      exact .start w (again G f r a)
  | @again o ops n s s' r a =>
    cases F with
    | start w G =>
      obtain ⟨l, h1, h2, rfl⟩ := walk_cons w
      exact .inside rfl r h2 h1 (again (skip G h2 r) h2 r a)
    | inside e r f w G =>
      cases e
      exact .inside rfl r f w (again G f r a)
  | @skip o ops n s r =>
    cases F with
    | start w G =>
      obtain ⟨l, h1, h2, rfl⟩ := walk_cons w
      exact .start h1 (skip G h2 r)
    | inside e r f w G =>
      cases e
      exact .start w G
  | jump m hb =>
    cases F with
    | start w G => exact enter ok w G m hb
    | inside e => cases e

theorem not_wrong {c : Config} (F : Fits t cs c) : ¬ Wrong c := by
  rintro ⟨o, ops, e, h⟩
  cases F with
  | start w G =>
    rw [e] at w
    obtain ⟨l, h1, f, rfl⟩ := walk_cons w
    have use : ∀ x q i, (o.before l).testBit x = true → c.state.held x q i → ¬ c.state.broken i :=
      fun x q i hx hi => G.inv.lives.good x q i i hx hi (G.inv.base.tree.self (G.inv.base.old _ _ _ hi))
    rcases h with ⟨i, u, b⟩ | h | h
    · cases o with
      | look w' pl => exact use _ _ i (base_read pl l u.1) u.2 b
      | borrow w' pl _ _ => exact use _ _ i (base_read pl l u.1) u.2 b
      | copy x _ _ => exact u.elim fun q h => use x q i ((bit_with _ _ _).2 (.inr rfl)) h b
      | move x _ _ => exact u.elim fun q h => use x q i ((bit_with _ _ _).2 (.inr rfl)) h b
      | limit x _ => exact u.elim fun q h => use x q i ((bit_with _ _ _).2 (.inr rfl)) h b
      | hand x => exact u.elim fun q h => use x q i ((bit_with _ _ _).2 (.inr rfl)) h b
      | _ => exact u
    · cases o with
      | need x q =>
        obtain ⟨a, h, m⟩ := h
        have := List.all_eq_true.1 f _ (G.void x a h)
        simp [m] at this
      | _ => exact h
    · cases o with
      | limit x ls =>
        obtain ⟨q, i, j, m, l', hi, hj, er, ec, lab, no⟩ := h
        have B := G.inv.base
        have li := B.old _ _ _ hi
        obtain ⟨n, h2, h3, _⟩ :=
          B.others j m l' (Nat.lt_of_le_of_lt (B.tree.up li hj).1 li) ec er lab
        have z := G.inv.lives.labs x q i j l' ((bit_with _ _ _).2 (.inr rfl)) hi hj lab (.inl ec)
        have lt : l' < t.size := by
          rcases Nat.lt_or_ge l' t.size with a | a
          · exact a
          · simp [a] at h2
        have := List.all_eq_true.1 f l' (by simpa using lt)
        simp [z, h2, h3, no] at this
      | _ => exact h
  | inside e' r =>
    rw [e] at e'
    cases e'
    cases o <;> first | (cases r; done) | exact h.elim (fun ⟨_, u, _⟩ => u) (·.elim id id)

/-- A program that the checker accepts, whatever way it takes, never uses a reference that an access
of somebody else has broken, never needs a value where there is none, and says truly from whom its
result borrows. -/
theorem safe (ok : check p t cs = true) {c : Config} (r : Reach p c) : ¬ Wrong c := by
  refine not_wrong (t := t) (cs := cs) ?_
  induction r with
  | first hb => exact fits_first ok hb
  | go _ g ih => exact fits_go ok ih g

/- Nothing is taken for granted but what all of Lean uses. -/
/-- info: 'Melo.safe' depends on axioms: [propext, Classical.choice, Quot.sound] -/
#guard_msgs in
#print axioms safe

end Melo
