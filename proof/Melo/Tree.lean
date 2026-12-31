/- Tree.lean - Facts on references.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT -/

import Melo.Check

/-! Facts on references and those that they were made through. -/

namespace Melo

variable {s : State}

/-- Each reference is new, or was made through an older one and points into what that points to. -/
def Tree (s : State) : Prop :=
  ∀ i, i < s.next → (s.ref i).chain = [i] ∨ ∃ o q, o < i ∧ (s.ref i).chain = i :: (s.ref o).chain ∧
    (s.ref i).reg = (s.ref o).reg ∧ (s.ref i).path = (s.ref o).path ++ q ∧
    ((s.ref i).excl = true → (s.ref o).excl = true)

theorem Tree.self (T : Tree s) {i} (h : i < s.next) : i ∈ (s.ref i).chain := by
  rcases T i h with e | ⟨o, q, _, e, _⟩ <;> simp [e]

/-- What is so for all references that this one was made through. -/
theorem Tree.up (T : Tree s) {i j} (h : i < s.next) (m : j ∈ (s.ref i).chain) :
    j ≤ i ∧ (s.ref j).reg = (s.ref i).reg ∧ (∃ r, (s.ref i).path = (s.ref j).path ++ r) ∧
      ((s.ref i).excl = true → (s.ref j).excl = true) ∧
      ∀ k, k ∈ (s.ref j).chain → k ∈ (s.ref i).chain := by
  induction i using Nat.strongRecOn with
  | _ i ih =>
    rcases T i h with e | ⟨o, q, lt, e, er, ep, ex⟩
    · rw [e] at m
      obtain rfl : j = i := by simpa using m
      exact ⟨Nat.le_refl _, rfl, ⟨[], by simp⟩, id, fun _ => id⟩
    · rw [e] at m
      rcases List.mem_cons.1 m with rfl | m
      · exact ⟨Nat.le_refl _, rfl, ⟨[], by simp⟩, id, fun _ => id⟩
      · obtain ⟨a, b, ⟨r, c⟩, d, f⟩ := ih o lt (by omega) m
        refine ⟨by omega, by rw [b, er], ⟨r ++ q, by rw [ep, c, List.append_assoc]⟩,
          fun x => d (ex x), fun k hk => ?_⟩
        rw [e]
        exact List.mem_cons_of_mem _ (f k hk)

/-- On the way from `o` down to `j` is one that was made through `o` directly. -/
theorem Tree.child (T : Tree s) {j o} (h : j < s.next) (m : o ∈ (s.ref j).chain) (ne : o ≠ j) :
    ∃ c, c ∈ (s.ref j).chain ∧ o < c ∧ (s.ref c).chain = c :: (s.ref o).chain := by
  induction j using Nat.strongRecOn with
  | _ j ih =>
    rcases T j h with e | ⟨u, q, lt, e, _⟩
    · rw [e] at m
      exact absurd (by simpa using m) ne
    · have m' := m
      rw [e] at m'
      rcases List.mem_cons.1 m' with rfl | m'
      · exact absurd rfl ne
      · by_cases x : o = u
        · subst x
          exact ⟨j, T.self h, lt, e⟩
        · obtain ⟨c, a, b, d⟩ := ih u lt (by omega) m' x
          exact ⟨c, by rw [e]; exact List.mem_cons_of_mem _ a, b, d⟩

/-- The first one was made through none. -/
theorem Tree.top (T : Tree s) {j} (h : j < s.next) :
    ∃ k, k ∈ (s.ref j).chain ∧ (s.ref k).chain = [k] := by
  induction j using Nat.strongRecOn with
  | _ j ih =>
    rcases T j h with e | ⟨u, q, lt, e, _⟩
    · exact ⟨j, T.self h, e⟩
    · obtain ⟨k, a, b⟩ := ih u lt (by omega)
      exact ⟨k, by rw [e]; exact List.mem_cons_of_mem _ a, b⟩

/-- A reference is made through itself only if that is the same one. -/
theorem Tree.notin (T : Tree s) {i j} (h : i < s.next) (lt : i < j) : j ∉ (s.ref i).chain :=
  fun m => absurd (T.up h m).1 (by omega)

end Melo
