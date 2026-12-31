/- Bits.lean - Facts on the sets of the checker.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Check

/-! What the sets of the checker mean. -/

namespace Melo

theorem bit_one (a x : Nat) : (1 <<< a).testBit x = decide (a = x) := by
  rw [Nat.one_shiftLeft, Nat.testBit_two_pow]

theorem within_bit {a b x : Nat} (h : within a b = true) (m : a.testBit x = true) :
    b.testBit x = true := by
  have e : a &&& b = a := by simpa [within] using h
  rw [← e, Nat.testBit_and] at m
  simp_all

theorem cut_bit (a m x : Nat) : (cut a m).testBit x = (a.testBit x && !m.testBit x) := by
  simp only [cut, Nat.testBit_xor, Nat.testBit_and]
  cases a.testBit x <;> cases m.testBit x <;> rfl

theorem row_join {r : Array Nat} {d : Nat} (v x : Nat) (h : d < r.size) :
    row (join r d v) x = if x = d then row r d ||| v else row r x := by
  unfold row join
  rw [Array.getElem?_setIfInBounds]
  by_cases e : d = x
  · subst e; simp [h, row]
  · simp [e, Ne.symm e]

theorem row_cut (r : Array Nat) (m x : Nat) : row (r.map (cut · m)) x = cut (row r x) m := by
  unfold row
  rw [Array.getElem?_map]
  cases r[x]? <;> simp [cut]

theorem row_drop (r : Array Nat) {x y : Nat} (h : y ≠ x) : row (r.setIfInBounds x 0) y = row r y := by
  unfold row
  rw [Array.getElem?_setIfInBounds, ite_eq_right (Ne.symm h)]

theorem row_out {r : Array Nat} {x : Nat} (h : r.size ≤ x) : row r x = 0 := by
  simp [row, h]

private theorem fold_or {α : Type} (f : α → Nat) (b : Nat) (xs : List α) (u : Nat) :
    (xs.foldl (fun u x => u ||| f x) u).testBit b = (u.testBit b || xs.any fun x => (f x).testBit b)
    := by
  induction xs generalizing u with
  | nil => simp
  | cons x xs ih => simp [ih, Nat.testBit_or, Bool.or_assoc]

theorem union_bit {r : Array Nat} {live x l : Nat} (h : live.testBit x = true)
    (m : (row r x).testBit l = true) : (union r live).testBit l = true := by
  unfold union
  rw [fold_or, Bool.or_eq_true, List.any_eq_true]
  refine .inr ⟨x, ?_, by simp [h, m]⟩
  by_cases lt : x < r.size
  · simpa using lt
  · rw [row_out (by omega)] at m
    simp at m

theorem free_bit {t : Array Loan} {r : Array Nat} {live : Nat} {f : Loan → Bool}
    (h : free t r live f = true) {x l : Nat} {n : Loan} (hx : live.testBit x = true)
    (hl : (row r x).testBit l = true) (hn : t[l]? = some n) : f n = false := by
  unfold free at h
  have lt : l < t.size := by
    rcases Nat.lt_or_ge l t.size with a | a
    · exact a
    · simp [a] at hn
  have := (List.all_eq_true.1 h) l (by simpa using lt)
  rw [hn] at this
  simpa [union_bit hx hl] using this

/-- A loan is cut only if it goes through `x`. -/
theorem loansBy_bit {t : Array Loan} {x l : Nat} {n : Loan} (hn : t[l]? = some n)
    (h : (loansBy t x).testBit l = true) : n.place.base = x ∧ n.place.deref.isSome = true := by
  unfold loansBy at h
  rw [fold_or] at h
  simp only [Nat.zero_testBit, Bool.false_or, List.any_eq_true] at h
  obtain ⟨k, _, hk⟩ := h
  unfold loansBy.bit at hk
  cases c : t[k]? with
  | none => simp [c] at hk
  | some o =>
    simp only [c] at hk
    split at hk
    · rename_i y
      rw [bit_one] at hk
      have : k = l := by simpa using hk
      subst this
      rw [hn] at c
      cases c
      simpa using y
    · simp at hk

theorem lives_bit {cs : Array Claim} {next : List Nat} {i x : Nat} {c : Claim} (h : i ∈ next)
    (hc : cs[i]? = some c) (m : c.live.testBit x = true) :
    (next.foldl (fun u i => u ||| liveAt cs i) 0).testBit x = true := by
  rw [fold_or, Bool.or_eq_true, List.any_eq_true]
  exact .inr ⟨i, h, by simp [liveAt, hc, m]⟩

end Melo
