#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include "Params.h"
#include "DSP/EQ.h"

// Textos de ayuda (se muestran en la barra inferior al pasar el mouse)
inline juce::String helpFor (const juce::String& id)
{
    static const std::map<juce::String, juce::String> m = []
    {
        std::map<juce::String, juce::String> h;
        auto A = [&] (const char* k, const char* v) { h[k] = juce::String::fromUTF8 (v); };

        // ---- globales
        A (ID::inGain, "INPUT: ganancia de entrada antes de todo el procesamiento. Ajústala para que la voz llegue sobre -18 dBFS.");
        A (ID::outGain, "OUTPUT: volumen final, después de todos los efectos.");
        A (ID::mix, "DRY/WET: mezcla global entre la voz original (0 %) y la procesada (100 %).");
        A (ID::width, "WIDTH: ancho estéreo de la salida. 100 % = normal, 0 % = mono, 200 % = más ancho.");
        A (ID::limOn, "LIMITER: activa el limitador final que impide que la señal pase del techo (evita distorsión digital).");
        A (ID::limCeil, "CEILING: nivel máximo de salida permitido. -0.3 dB es un valor seguro para exportar.");
        A (ID::eqCompOrder, "ORDEN EQ/COMP: 'EQ > Comp' corrige el tono antes de comprimir (lo habitual). 'Comp > EQ' da forma al tono después de comprimir.");

        // ---- gate
        A (ID::gateOn, "GATE: baja el volumen cuando no hablas ni cantas, para quitar ruido de fondo y respiraciones.");
        A (ID::gateThresh, "THRESHOLD: nivel bajo el cual la puerta se cierra. Súbelo hasta que el ruido desaparezca entre frases sin cortar la voz.");
        A (ID::gateRange, "RANGE: cuánto baja el volumen con la puerta cerrada. -80 dB = silencio total, -12 dB = suave y natural.");
        A (ID::gateAttack, "ATTACK: rapidez con que se abre la puerta al empezar la voz. Si es muy lento se corta el inicio de las palabras.");
        A (ID::gateHold, "HOLD: tiempo que la puerta sigue abierta después de que baja la voz. Evita cortes entre sílabas.");
        A (ID::gateRelease, "RELEASE: rapidez con que se cierra la puerta. Más largo = cierre más natural.");

        // ---- low cut
        A (ID::hpfOn, "LOW CUT: activa el filtro que elimina graves inútiles (golpes de micrófono, ruido de aire, retumbo).");
        A (ID::hpfFreq, "FREQ: por debajo de esta frecuencia se cortan los graves. Unos 80-100 Hz en voz masculina, 100-140 Hz en voz femenina.");
        A (ID::hpfSlope, "SLOPE: inclinación del filtro. 24 dB/oct corta más fuerte y rápido que 12 dB/oct.");

        // ---- de-esser
        A (ID::deessOn, "DE-ESSER: activa el reductor de sibilancias (las letras 's' y 'sh' demasiado agudas y molestas).");
        A (ID::deessFreq, "FREQUENCY: zona donde suenan las 's'. Normalmente entre 5 y 9 kHz; en voces femeninas suele ser más alto.");
        A (ID::deessThresh, "THRESHOLD: nivel de sibilancia a partir del cual actúa. Bájalo hasta que las 's' fuertes se suavicen.");
        A (ID::deessRange, "MAX RED.: reducción máxima que puede aplicar. Valores muy altos pueden hacer que la voz suene ceceosa.");
        A (ID::deessMode, "MODE: 'Split-band' reduce solo la zona aguda (más natural). 'Wideband' baja toda la voz cuando aparece una 's'.");

        // ---- rider
        A (ID::riderOn, "VOCAL RIDER: sube y baja el volumen solo, como si movieras un fader a mano, para igualar frases bajas y altas.");
        A (ID::riderTarget, "TARGET: nivel al que el rider intenta llevar la voz.");
        A (ID::riderRange, "RANGE: máximo de dB que puede subir o bajar el volumen.");
        A (ID::riderSpeed, "SPEED: rapidez de reacción. Bajo = lento y suave, alto = más rápido.");

        // ---- EQ
        A (ID::eqOn, "EQ: activa o desactiva todo el ecualizador de 6 bandas.");
        const char* bandName[6] { "BANDA 1 (shelf de graves)", "BANDA 2 (campana, zona de 'cajón')", "BANDA 3 (campana, medios)",
                                  "BANDA 4 (campana, presencia)", "BANDA 5 (campana, brillo)", "BANDA 6 (shelf de agudos)" };
        const char* bandTip[6]  { "sube o baja todos los graves por debajo de la frecuencia. Da cuerpo (+) o quita retumbo (-).",
                                  "se usa para quitar turbidez o sonido 'encajonado' (prueba -2 a -4 dB cerca de 250-400 Hz).",
                                  "controla la nasalidad y el cuerpo de la voz (400 Hz - 1.5 kHz).",
                                  "da presencia e inteligibilidad a la voz (2-5 kHz). Con cuidado: demasiado suena áspero.",
                                  "aporta definición y brillo (5-8 kHz).",
                                  "sube o baja todos los agudos por encima de la frecuencia. Da aire y brillo (+)." };
        for (int i = 0; i < 6; ++i)
        {
            auto n = juce::String::fromUTF8 (bandName[i]);
            h[vf::eqId (i, 0)] = n + juce::String::fromUTF8 (": activa o desactiva esta banda. Esta banda ") + juce::String::fromUTF8 (bandTip[i]);
            h[vf::eqId (i, 1)] = n + juce::String::fromUTF8 (": FREQ, frecuencia central de la banda.");
            h[vf::eqId (i, 2)] = n + juce::String::fromUTF8 (": GAIN, sube (+) o baja (-) el volumen de esta zona de frecuencias.");
            h[vf::eqId (i, 3)] = n + juce::String::fromUTF8 (": Q, ancho de la banda. Alto = estrecha y precisa, bajo = amplia y suave.");
        }

        // ---- compresor
        A (ID::compOn, "COMPRESSOR: reduce la diferencia entre las partes suaves y fuertes para una voz más pareja y presente.");
        A (ID::compMode, "CHARACTER: 'Clean' = transparente. 'Opto' = suave y musical (ideal para voz). 'FET' = rápido y con carácter (rap, rock).");
        A (ID::compThresh, "THRESHOLD: nivel desde el cual empieza a comprimir. Más bajo = comprime más.");
        A (ID::compRatio, "RATIO: intensidad de la compresión. 2:1 es suave, 4:1 firme, 10:1 o más casi un limitador.");
        A (ID::compAttack, "ATTACK: rapidez de reacción. Lento deja pasar el golpe inicial de cada palabra (más pegada), rápido lo aplana.");
        A (ID::compRelease, "RELEASE: rapidez con que suelta la compresión. Muy corto puede producir un efecto de 'bombeo'.");
        A (ID::compKnee, "KNEE: suavidad de la transición. Alto = compresión más gradual y natural.");
        A (ID::compMakeup, "MAKEUP: ganancia que se suma para compensar el volumen que baja la compresión.");
        A (ID::compAuto, "AUTO GAIN: compensa automáticamente el volumen perdido al comprimir.");
        A (ID::compScHpf, "SC HPF: filtro de graves solo para la detección. Evita que los graves hagan comprimir de más.");
        A (ID::compMix, "MIX: mezcla entre la voz sin comprimir y la comprimida (compresión paralela). 100 % = todo comprimido.");

        // ---- saturacion / air
        A (ID::satOn, "SATURATION: añade armónicos y calidez, como un equipo analógico.");
        A (ID::satType, "TYPE: 'Tube' = cálido. 'Tape' = suave y redondo. 'Diode' = más áspero y agresivo.");
        A (ID::satDrive, "DRIVE: cantidad de saturación.");
        A (ID::satTone, "TONE: recorta los agudos de la saturación para que no suene áspera.");
        A (ID::satMix, "MIX: cuánta señal saturada se mezcla con la original.");
        A (ID::airOn, "AIR: activa un realce de agudos muy altos que da apertura y brillo a la voz.");
        A (ID::airGain, "GAIN: cantidad de brillo añadido.");
        A (ID::airFreq, "FREQUENCY: desde dónde empieza el realce de agudos.");

        // ---- doubler
        A (ID::dblOn, "DOUBLER: crea copias ligeramente retrasadas y desafinadas para un efecto de voz doble, más ancha y llena.");
        A (ID::dblDelay, "DELAY: retraso de las voces dobles. Entre 15 y 30 ms suena natural.");
        A (ID::dblDepth, "DETUNE: cuánta variación de afinación y tiempo tienen las copias.");
        A (ID::dblWidth, "WIDTH: reparto de las copias en el campo estéreo.");
        A (ID::dblMix, "MIX: volumen de las voces dobles.");

        // ---- delay
        A (ID::dlyOn, "DELAY: activa el efecto de eco.");
        A (ID::dlySync, "TEMPO SYNC: activo = los ecos siguen el tempo de tu DAW (notas). Apagado = tiempo libre en milisegundos.");
        A (ID::dlyPingPong, "PING-PONG: los ecos rebotan alternando entre izquierda y derecha.");
        A (ID::dlyNoteL, "NOTE L: duración del eco izquierdo en valores musicales (1/4 = negra, 1/8 = corchea, 'T' = tresillo, '.' = con puntillo).");
        A (ID::dlyNoteR, "NOTE R: duración del eco derecho en valores musicales.");
        A (ID::dlyTimeL, "TIME L: tiempo del eco izquierdo en milisegundos (solo con Tempo Sync apagado).");
        A (ID::dlyTimeR, "TIME R: tiempo del eco derecho en milisegundos (solo con Tempo Sync apagado).");
        A (ID::dlyFeedback, "FEEDBACK: cuántas repeticiones se escuchan. Alto = muchos ecos seguidos.");
        A (ID::dlyLowCut, "LOW CUT: quita graves de los ecos para no ensuciar la mezcla.");
        A (ID::dlyHighCut, "HIGH CUT: apaga los agudos de los ecos para que sean más oscuros y discretos.");
        A (ID::dlyMod, "MOD: movimiento leve en el tiempo del eco, da un efecto tipo cinta o chorus.");
        A (ID::dlyDuck, "DUCK: baja el eco mientras cantas y lo deja subir en los silencios, para que la voz se mantenga clara.");
        A (ID::dlyMix, "MIX: volumen del eco.");

        // ---- reverb
        A (ID::revOn, "REVERB: activa el efecto de reverberación (sensación de espacio).");
        A (ID::revType, "TYPE: 'Room' = sala pequeña. 'Plate' = placa clásica y brillante (muy usada en voz). 'Chamber' = cámara. 'Hall' = sala de conciertos. 'Cathedral' = enorme.");
        A (ID::revPreDelay, "PRE-DELAY: pausa antes de que empiece la reverb. Separa la voz del ambiente y mantiene la claridad.");
        A (ID::revSize, "SIZE: tamaño del espacio simulado.");
        A (ID::revDecay, "DECAY: duración de la cola de reverb, en segundos.");
        A (ID::revDamp, "DAMPING: a partir de qué frecuencia la reverb se oscurece al apagarse. Bajo = más oscura y natural.");
        A (ID::revLowCut, "LOW CUT: quita graves de la reverb para evitar turbidez.");
        A (ID::revHighCut, "HIGH CUT: quita agudos de la reverb.");
        A (ID::revWidth, "WIDTH: ancho estéreo de la reverb.");
        A (ID::revMod, "MOD: movimiento sutil que evita un sonido metálico en la cola.");
        A (ID::revDuck, "DUCK: baja la reverb mientras cantas y la sube en los silencios, manteniendo la voz clara.");
        A (ID::revMix, "MIX: volumen de la reverb.");
        return h;
    }();
    auto it = m.find (id);
    return it != m.end() ? it->second : juce::String();
}
