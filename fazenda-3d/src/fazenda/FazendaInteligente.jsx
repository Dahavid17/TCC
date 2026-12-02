import { Suspense, useCallback, useMemo, useRef, useState } from "react";
import { Canvas } from "@react-three/fiber";
import { Cena } from "./Cena";
import { Legenda } from "./Legenda";
import { RELES, SENSORES } from "./dados/sensores";
import { statusDoSensor } from "./dados/status";
import { useLeiturasSimuladas } from "./dados/useLeiturasSimuladas";
import "./fazenda.css";

const ZOOM_MIN = 0.6;
const ZOOM_MAX = 2.4;

// Componente principal. Ocupa 100% do elemento pai (dê uma altura a ele).
//   intervaloMs    de quanto em quanto tempo os sensores simulados atualizam
//   leiturasReais  leituras de sensores reais ({ [sensorId]: { origem: "real", campos, ... } });
//                  substituem as simuladas desses sensores (ver dados/leiturasDoMarketplace.js)
//   incorporado    modo para embutir numa página com rolagem: sem zoom pela roda do mouse
//                  (botões + e −) e com rolagem vertical liberada no toque
//   grupos         mostra só os sensores destes grupos (ex.: ["plantacao", "estufa"]); null = todos
export function FazendaInteligente({ intervaloMs = 1500, leiturasReais = null, grupos = null, incorporado = false, titulo = "Fazenda Inteligente", className = "" }) {
    const simuladas = useLeiturasSimuladas(SENSORES, intervaloMs);
    const chaveGrupos = grupos ? grupos.join(",") : "";
    const sensores = useMemo(
        () => (chaveGrupos ? SENSORES.filter((s) => chaveGrupos.split(",").includes(s.grupo)) : SENSORES),
        [chaveGrupos]
    );
    const [selecionado, setSelecionado] = useState(null);
    const [emFoco, setEmFoco] = useState(null);
    const [zoomFator, setZoomFator] = useState(1);

    const estadoReles = useRef({ irrigacao: false, luz: false, exaustor: false, ventilacao: false });

    const leituras = useMemo(() => {
        const todas = {};
        for (const sensor of SENSORES) {
            todas[sensor.id] = leiturasReais?.[sensor.id] ?? { ...simuladas[sensor.id], origem: "simulado" };
        }

        // Sem relés vindos do site, liga/desliga cada um pelas leituras da cena (com folga,
        // como a placa e a Automação fazem), para os equipamentos reagirem aos sensores.
        if (!leiturasReais?.["estufa-reles"]) {
            const valor = (id, campo) => todas[id]?.campos[campo]?.valor;
            const e = estadoReles.current;
            const regra = (chave, v, liga, desliga) => {
                if (v === undefined || v === null) return;
                if (!e[chave] && liga(v)) e[chave] = true;
                else if (e[chave] && desliga(v)) e[chave] = false;
            };
            regra("irrigacao", valor("solo-umidade", "umidade"), (v) => v < 35, (v) => v > 55);
            regra("luz", valor("estufa-luminosidade", "lux"), (v) => v < 12000, (v) => v > 16000);
            regra("exaustor", valor("estufa-gas", "gas"), (v) => v >= 37, (v) => v <= 29);
            regra("ventilacao", valor("estufa-temperatura", "temperatura"), (v) => v > 28, (v) => v < 25);

            const campos = {};
            for (const rele of RELES) campos[rele.chave] = { valor: e[rele.chave] ? 1 : 0, historico: [e[rele.chave] ? 1 : 0] };
            todas["estufa-reles"] = { ...todas["estufa-reles"], campos };
        }

        return todas;
    }, [simuladas, leiturasReais]);

    const status = useMemo(
        () => Object.fromEntries(SENSORES.map((s) => [s.id, statusDoSensor(s, leituras[s.id])])),
        [leituras]
    );

    const alterarFoco = useCallback((id, ativo) => {
        setEmFoco((atual) => (ativo ? id : atual === id ? null : atual));
    }, []);

    const alternarSelecao = useCallback((id) => {
        setSelecionado((atual) => (atual === id ? null : id));
    }, []);

    const ajustarZoom = (fator) => setZoomFator((atual) => Math.min(ZOOM_MAX, Math.max(ZOOM_MIN, atual * fator)));

    return (
        <div className={`fazenda-3d ${incorporado ? "incorporado" : ""} ${className}`}>
            <Canvas shadows dpr={[1, 2]} onPointerMissed={() => setSelecionado(null)}>
                <Suspense fallback={null}>
                    <Cena
                        sensores={sensores}
                        leituras={leituras}
                        status={status}
                        selecionado={selecionado}
                        emFoco={emFoco}
                        onFoco={alterarFoco}
                        onSelecionar={alternarSelecao}
                        zoomPelaRoda={!incorporado}
                        zoomFator={zoomFator}
                    />
                </Suspense>
            </Canvas>

            <Legenda
                titulo={titulo}
                sensores={sensores}
                leituras={leituras}
                status={status}
                selecionado={selecionado}
                onSelecionar={alternarSelecao}
                comDadosReais={Boolean(leiturasReais)}
                incorporado={incorporado}
            />

            {incorporado && (
                <div className="fazenda-zoom" role="group" aria-label="Zoom da cena">
                    <button type="button" onClick={() => ajustarZoom(1.25)} aria-label="Aproximar" disabled={zoomFator >= ZOOM_MAX}>+</button>
                    <button type="button" onClick={() => ajustarZoom(0.8)} aria-label="Afastar" disabled={zoomFator <= ZOOM_MIN}>−</button>
                </div>
            )}

            <p className="fazenda-dica">
                {incorporado
                    ? "Passe o mouse ou toque nos marcadores · arraste para girar · + e − para aproximar"
                    : "Passe o mouse ou clique nos marcadores · arraste para girar · role para aproximar"}
            </p>
        </div>
    );
}
