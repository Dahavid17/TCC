import { RELES } from "./sensores";

// Converte os dados de backend/gestao/resumo.php do Marketplace Rural (leituras reais dos
// ESP32 do produtor) para o formato de leituras da cena.
//
// Aceita o resumo inteiro ({ sensores, silos, atuadores }) ou só a lista de sensores.
// Cada tipo do ESP32 alimenta um marcador da cena; os marcadores sem correspondente
// continuam simulados (e aparecem como "Simulado").
export const MAPA_TIPOS_REAIS = {
    umidade_solo: { id: "solo-umidade", campo: "umidade" },
    temperatura: { id: "estufa-temperatura", campo: "temperatura" },
    umidade_ar: { id: "estufa-umidade", campo: "umidade" },
    luminosidade: { id: "estufa-luminosidade", campo: "lux" },
    gas: { id: "estufa-gas", campo: "gas" },
};

function leitura(dispositivo, segundos, campos) {
    return {
        origem: "real",
        dispositivo,
        segundosSemSinal: segundos,
        atualizadoEm: new Date(Date.now() - segundos * 1000),
        campos,
    };
}

export function leiturasDoResumo(dados = []) {
    const { sensores = [], silos = [], atuadores = [] } = Array.isArray(dados) ? { sensores: dados } : dados || {};
    const reais = {};

    for (const sensor of sensores) {
        const alvo = MAPA_TIPOS_REAIS[sensor.tipo];

        // Se houver mais de uma placa com o mesmo tipo, vale a primeira com leitura.
        if (!alvo || reais[alvo.id] || sensor.valor === null || sensor.valor === undefined) continue;

        reais[alvo.id] = leitura(sensor.codigo, sensor.segundos_sem_sinal ?? 0, {
            [alvo.campo]: {
                valor: sensor.valor,
                historico: sensor.historico?.length ? sensor.historico : [sensor.valor],
            },
        });
    }

    // Silo: o primeiro com nível medido (ultrassônico da placa ou o silo da estação de exemplo).
    const silo = silos.find((s) => s.nivel_pct !== null && s.nivel_pct !== undefined);
    if (silo) {
        const toneladas = silo.peso_kg !== null && silo.peso_kg !== undefined ? silo.peso_kg / 1000 : null;
        reais["silo-nivel"] = leitura(silo.placa || silo.codigo, silo.segundos_sem_sinal ?? 0, {
            nivel: { valor: silo.nivel_pct, historico: silo.historico?.length ? silo.historico : [silo.nivel_pct] },
            ...(toneladas !== null && {
                toneladas: { valor: toneladas, historico: [toneladas] },
                sacas: { valor: (toneladas * 1000) / 60, historico: [(toneladas * 1000) / 60] },
            }),
        });
    }

    // Relés: estado real informado pela placa (ou o estado da Automação da página).
    const comEstado = atuadores.filter((a) => a.ligado !== null && a.ligado !== undefined);
    if (comEstado.length) {
        const campos = {};
        for (const rele of RELES) {
            const a = comEstado.find((x) => x.id === rele.chave);
            if (a) campos[rele.chave] = { valor: a.ligado ? 1 : 0, historico: [a.ligado ? 1 : 0] };
        }
        const maisRecente = Math.min(...comEstado.map((a) => a.segundos_sem_sinal ?? 0));
        const registro = leitura(comEstado[0].codigo || "ESP32", maisRecente, campos);
        // Estado vindo da Automação da página (sem relé físico): continua marcado como simulado.
        if (comEstado.every((a) => a.simulado)) registro.origem = "pagina";
        reais["estufa-reles"] = registro;
    }

    return reais;
}
