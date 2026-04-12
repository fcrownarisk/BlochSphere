using System;

class BlochSphereSummary
{
    static void Main()
    {
        Console.WriteLine("=== Bloch Sphere Axis Summary ===\n");

        Console.WriteLine("X-Axis (|+⟩ ↔ |−⟩ basis):");
        Console.WriteLine("  • Represents the superposition of |0⟩ and |1⟩ with equal amplitude but relative phase 0 or π.");
        Console.WriteLine("  • Positive X: |+⟩ = (|0⟩ + |1⟩)/√2");
        Console.WriteLine("  • Negative X: |−⟩ = (|0⟩ − |1⟩)/√2");
        Console.WriteLine("  • Corresponds to the eigenstates of the Pauli X operator.\n");

        Console.WriteLine("Y-Axis (|+i⟩ ↔ |−i⟩ basis):");
        Console.WriteLine("  • Represents superposition with a relative phase of ±π/2.");
        Console.WriteLine("  • Positive Y: |+i⟩ = (|0⟩ + i|1⟩)/√2");
        Console.WriteLine("  • Negative Y: |−i⟩ = (|0⟩ − i|1⟩)/√2");
        Console.WriteLine("  • Corresponds to the eigenstates of the Pauli Y operator.\n");

        Console.WriteLine("Z-Axis (|0⟩ ↔ |1⟩ basis):");
        Console.WriteLine("  • Represents the computational basis states.");
        Console.WriteLine("  • Positive Z (north pole): |0⟩");
        Console.WriteLine("  • Negative Z (south pole): |1⟩");
        Console.WriteLine("  • Corresponds to the eigenstates of the Pauli Z operator.\n");

        Console.WriteLine("General point on Bloch sphere:");
        Console.WriteLine("  |ψ⟩ = cos(θ/2)|0⟩ + e^(iφ) sin(θ/2)|1⟩");
        Console.WriteLine("  • θ ∈ [0, π] : polar angle from Z-axis");
        Console.WriteLine("  • φ ∈ [0, 2π): azimuthal angle in X-Y plane");

        Console.WriteLine("\nPress any key to exit...");
        Console.ReadKey();
    }
}
