import { memo, useRef } from "react";
import { useFrame } from "@react-three/fiber";
import { CORES } from "./materiais";

// Silo de grãos com o HC-SR04 na tampa (como a maquete) e um indicador de nível na frente.
// O indicador acompanha o sensor "silo-nivel" (real ou simulado) e fica vermelho abaixo de 20%.
export const SILO = { x: 8.6, z: 0.6 };
const RAIO = 0.95;
const ALTURA = 3.2;
const BASE = 0.12;
const GAUGE = 2.6;
const ANEIS = [0.7, 1.5, 2.3, 3.05];

export const Silo = memo(function Silo({ nivel = 60 }) {
    const preenchimento = useRef();
    const material = useRef();
    const atual = useRef(nivel);

    useFrame((_, delta) => {
        // Anda suave até o nível novo (o sensor atualiza em saltos).
        atual.current += (nivel - atual.current) * Math.min(1, delta * 3);
        const h = Math.max(0.02, (GAUGE * atual.current) / 100);
        if (preenchimento.current) {
            preenchimento.current.scale.y = h;
            preenchimento.current.position.y = BASE + 0.25 + h / 2;
        }
        if (material.current) material.current.color.set(atual.current < 20 ? "#e5484d" : CORES.milho);
    });

    return (
        <group position={[SILO.x, 0, SILO.z]}>
            {/* Base de concreto */}
            <mesh position={[0, 0.06, 0]} receiveShadow>
                <cylinderGeometry args={[RAIO + 0.35, RAIO + 0.4, 0.12, 12]} />
                <meshStandardMaterial color={CORES.concreto} flatShading />
            </mesh>

            {/* Corpo metálico, anéis e teto cônico */}
            <mesh position={[0, BASE + ALTURA / 2, 0]} castShadow receiveShadow>
                <cylinderGeometry args={[RAIO, RAIO, ALTURA, 14]} />
                <meshStandardMaterial color="#e4eaee" metalness={0.08} roughness={0.6} flatShading />
            </mesh>
            {ANEIS.map((y) => (
                <mesh key={y} position={[0, BASE + y, 0]}>
                    <cylinderGeometry args={[RAIO + 0.02, RAIO + 0.02, 0.05, 14]} />
                    <meshStandardMaterial color={CORES.metal} flatShading />
                </mesh>
            ))}
            <mesh position={[0, BASE + ALTURA + 0.4, 0]} castShadow>
                <coneGeometry args={[RAIO + 0.1, 0.8, 14]} />
                <meshStandardMaterial color="#cfd8de" metalness={0.08} roughness={0.6} flatShading />
            </mesh>

            {/* HC-SR04 na tampa: placa azul com os dois "olhos" */}
            <group position={[0.35, BASE + ALTURA + 0.55, 0.35]} rotation={[0, Math.PI / 4, 0]}>
                <mesh>
                    <boxGeometry args={[0.36, 0.06, 0.18]} />
                    <meshStandardMaterial color="#2b6cb0" />
                </mesh>
                {[-0.09, 0.09].map((x) => (
                    <mesh key={x} position={[x, 0.06, 0]}>
                        <cylinderGeometry args={[0.06, 0.06, 0.08, 10]} />
                        <meshStandardMaterial color="#c0c7cc" metalness={0.6} roughness={0.3} />
                    </mesh>
                ))}
            </group>

            {/* Indicador de nível virado para a câmera (+X, +Z) */}
            <group rotation={[0, Math.PI / 4, 0]}>
                <mesh position={[0, BASE + 0.25 + GAUGE / 2, RAIO + 0.03]}>
                    <boxGeometry args={[0.34, GAUGE + 0.08, 0.04]} />
                    <meshStandardMaterial color="#38444b" />
                </mesh>
                <mesh ref={preenchimento} position={[0, BASE + 0.25, RAIO + 0.06]}>
                    <boxGeometry args={[0.26, 1, 0.03]} />
                    <meshStandardMaterial ref={material} color={CORES.milho} emissive="#5a4300" emissiveIntensity={0.25} />
                </mesh>
            </group>

            {/* Escada lateral */}
            <group rotation={[0, -Math.PI / 4, 0]}>
                {[-0.14, 0.14].map((x) => (
                    <mesh key={x} position={[x, BASE + ALTURA / 2, RAIO + 0.08]}>
                        <boxGeometry args={[0.03, ALTURA, 0.03]} />
                        <meshStandardMaterial color={CORES.metal} />
                    </mesh>
                ))}
                {Array.from({ length: 10 }, (_, i) => (
                    <mesh key={i} position={[0, BASE + 0.3 + i * 0.3, RAIO + 0.08]}>
                        <boxGeometry args={[0.28, 0.025, 0.025]} />
                        <meshStandardMaterial color={CORES.metal} />
                    </mesh>
                ))}
            </group>
        </group>
    );
});
