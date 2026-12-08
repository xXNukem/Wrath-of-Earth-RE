# IM-018A — Interacción con el escenario, nivel 000

Espacio prueba puertas centradas en 1042:2DC8h. Una puerta bloqueada consume el uso. Si queda disponible, 27D1h llama a 6894h con SI=6. 2EFCh busca puertas por celda. [IM-017B](normal-renderer.md#im-017b--puertas-del-nivel-000)

El sexto flujo de 000 (+4589Fh) contiene el guion en GS:8E7CEh. Su palabra +06h apunta a 0564h. Con profundidad GS:E814h ≤10000h, 6894h copia celda central GS:E812h y cara GS:F096h a FS:4BA2h/4BA4h. El predicado 0Bh compara ambas en 809Ch.

La tabla CS:690Eh despacha acciones. 03h escribe A3 (GS:257DA2h+256y+x). 06h cambia el bit 7 de +03h y sigue +06h en los registros GS:5EFCEh+9i. 08h escribe la textura en +04h.

En DOSBox-X, Espacio en (78,25), cara 2, cambió A3 (97h→9Ah) y desbloqueó la puerta 188 (82h→02h, fase +08h=0). En (83,36), cara 3, desactivó el campo 28–36 (A9 20h→00h). Los controles (101,17), (110,26) y (113,5) desbloquearon la puerta 180 al alcanzar los tres A4h en A3.

El acceso (117,72) exige identificador 8, cara 1 y A3=56h (guion +0A58h). Las paredes (79–81,0) emiten mensajes (1Ah). Una clase independiente de terminal sigue sin confirmar.

Según VORTEX-ARCH-001, Vortex (`c2f5e35`, limpio) proyecta segmentos y desplaza hojas. WoE interpreta condiciones, enlaces y acciones.

Captura `research/validation/im018a/observations.txt`, líneas 3–9, SHA-256 `e0714c15729f87153ebe4775431815589976070f368b95113b4f6c8884f97694`.

## IM-018C — Efectos del guion

WOE.EXE, segmento 1042h, despacho CS:690Eh.

| Acción | Comportamiento original y dependencia |
|---|---|
| 05h | 6AC2h escribe 5 en GS:A1FAh. 2449h consume el uso alternativo. 8EB9h dibuja y decrementa el contador. WoE comunica el consumo. La animación depende del HUD. Espacio conserva su espera de 100h ticks. |
| 09h | 6C11h evalúa un operando, lo descarta y escribe nivel actual + 1 en GS:98C8h. 1453h compara con GS:98C6h y 14A6h llama al cargador. WoE entra en 001. La transición de paleta queda pendiente. |
| 1Ah, 26h | 762Eh encola texto mediante 83E0h. 7B7Dh dibuja texto mediante D210h. Dependen de la interfaz. |
| 20h–25h | 7931h espera y anima. 79F9h restaura H4.PCX. 7A4Ah carga Hn.PCX. 7ABEh redibuja. 7AE4h selecciona un recurso de animación. 7B3Bh traza una línea VGA. Dependen de la presentación 2D original. |
| 2Ch, 37h | 7CBDh sitúa una señal sonora en el centro de la celda. 7EDDh selecciona un SPC mediante 8654h. Ambos dependen del audio. |

El acceso por identificador requiere inventario. DOSBox-X, `research/validation/im018c/game.log`, líneas 4772, 5052 y 5539, SHA-256 `5646ec2696a9fc8689fb7891c9bcc5f1fdd8787b1b8acaaa29ab7a8217447193`. Tras Espacio en (78,25), A1FAh=05h. Desde (4,0), el par actual/solicitado recorrió 000/001→001/001.
