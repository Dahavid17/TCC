import { memo, useRef } from "react";
import { useFrame } from "@react-three/fiber";
import * as THREE from "three";
import { CORES } from "./materiais";

// Equipamentos ligados aos 4 relés da maquete. Cada um reage ao estado do relé:
//   irrigação (IN1)  aspersores da lavoura jogam água
//   luz (IN2)        luzes de cultivo da estufa acendem (ver Estufa.jsx)
//   exaustor (IN3)   exaustor gira e a luz de alarme pisca
//   ventilação (IN4) ventilador da estufa gira

// ---------- Ventilador / exaustor (hélice de 3 pás) ----------
export function Ventilador({ ligado, alarme = false, ...props }) {
    const helice = useRef();
    const luz = useRef();
    const velocidade = useRef(0);

    useFrame(({ clock }, delta) => {
        velocidade.current += ((ligado ? 14 : 0) - velocidade.current) * Math.min(1, delta * 2);
        if (helice.current) helice.current.rotation.z += velocidade.current * delta;
        if (luz.current) {
            const pisca = ligado && Math.sin(clock.elapsedTime * 8) > 0;
            luz.current.material.emissiveIntensity = pisca ? 2 : 0.05;
        }
    });

    return (
        <group {...props}>
            <mesh>
                <boxGeometry args={[0.7, 0.7, 0.08]} />
                <meshStandardMaterial color={CORES.estrutura} flatShading />
            </mesh>
            <mesh position={[0, 0, 0.03]} rotation={[Math.PI / 2, 0, 0]}>
                <cylinderGeometry args={[0.3, 0.3, 0.04, 16]} />
                <meshStandardMaterial color="#38444b" />
            </mesh>
            <group ref={helice} position={[0, 0, 0.07]}>
                {[0, 1, 2].map((i) => (
                    <mesh key={i} rotation={[0, 0, (i * Math.PI * 2) / 3]} position={[0, 0, 0]}>
                        <boxGeometry args={[0.08, 0.5, 0.02]} />
                        <meshStandardMaterial color={ligado ? "#9ad7f0" : "#b8c4cc"} />
                    </mesh>
                ))}
                <mesh>
                    <sphereGeometry args={[0.06, 8, 6]} />
                    <meshStandardMaterial color={CORES.metal} />
                </mesh>
            </group>
            {alarme && (
                <mesh ref={luz} position={[0, 0.45, 0.02]}>
                    <icosahedronGeometry args={[0.07, 0]} />
                    <meshStandardMaterial color="#ff5a5a" emissive="#ff2a2a" emissiveIntensity={0.05} />
                </mesh>
            )}
        </group>
    );
}

// ---------- Quadro dos relés (fica ao lado da porta da estufa; posição local da estufa) ----------
const LEDS = ["irrigacao", "luz", "exaustor", "ventilacao"];

export const QuadroReles = memo(function QuadroReles({ estados }) {
    const x = 3.72;
    const z = -1.6;

    return (
        <group position={[x, 0, z]}>
            <mesh position={[0, 0.6, 0]} castShadow>
                <boxGeometry args={[0.08, 1.2, 0.08]} />
                <meshStandardMaterial color={CORES.metal} />
            </mesh>
            <mesh position={[0.02, 1.25, 0]} castShadow>
                <boxGeometry args={[0.14, 0.5, 0.6]} />
                <meshStandardMaterial color="#e9eef1" flatShading />
            </mesh>
            {LEDS.map((chave, i) => (
                <mesh key={chave} position={[0.1, 1.25, -0.21 + i * 0.14]}>
                    <sphereGeometry args={[0.045, 8, 6]} />
                    <meshStandardMaterial
                        color={estados?.[chave] ? "#2ecc71" : "#4a5358"}
                        emissive={estados?.[chave] ? "#2ecc71" : "#000000"}
                        emissiveIntensity={estados?.[chave] ? 1.6 : 0}
                    />
                </mesh>
            ))}
        </group>
    );
});

// ---------- Aspersores da lavoura ----------
const ASPERSORES = [[-8.8, -3.6], [-6.0, -3.6], [-3.2, -3.6], [-8.8, 2.2], [-6.0, 2.2], [-3.2, 2.2]];

function Aspersor({ ligado, x, z, fase }) {
    const jato = useRef();

    useFrame(({ clock }) => {
        if (!jato.current) return;
        jato.current.visible = ligado;
        if (!ligado) return;
        const t = clock.elapsedTime + fase;
        jato.current.rotation.y = t * 2.5;
        jato.current.scale.setScalar(0.9 + Math.sin(t * 6) * 0.08);
        jato.current.material.opacity = 0.32 + Math.sin(t * 9) * 0.06;
    });

    return (
        <group position={[x, 0, z]}>
            <mesh position={[0, 0.45, 0]}>
                <cylinderGeometry args={[0.035, 0.035, 0.9, 6]} />
                <meshStandardMaterial color={CORES.metal} />
            </mesh>
            <mesh position={[0, 0.92, 0]}>
                <sphereGeometry args={[0.07, 8, 6]} />
                <meshStandardMaterial color="#2b6cb0" />
            </mesh>
            {/* Leque de água (cone aberto, de ponta para baixo) */}
            <mesh ref={jato} position={[0, 0.62, 0]} visible={ligado}>
                <coneGeometry args={[0.85, 0.6, 12, 1, true]} />
                <meshStandardMaterial color={CORES.agua} transparent opacity={0.32} depthWrite={false} side={THREE.DoubleSide} />
            </mesh>
        </group>
    );
}

export const Irrigacao = memo(function Irrigacao({ ligado }) {
    return (
        <group>
            {ASPERSORES.map(([x, z], i) => (
                <Aspersor key={i} x={x} z={z} fase={i * 0.7} ligado={ligado} />
            ))}
        </group>
    );
});
