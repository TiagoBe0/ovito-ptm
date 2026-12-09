# Monitor en vivo de corridas y tablero web (Kink)

Rama: `feature/ptm-dxa` (rama principal de Kink). Debe andar en Linux y Windows.

## Pedido (verbatim)

> me gustan 3 ,1 y 7 en ese orden. Crees que pdoria dejar corriendo un ovito web en esta pc para que mi director vea en vivo las corridas de mis clusters via url?

> desde cualquier lado tiene que poder. Entro corriendo ./sbergamin.sh en Documents , debe ver como minimo atomos , energias , aviso de perfomance

Orden acordado: (3) monitor en vivo → (1) línea de tiempo de eventos → (7) genealogía visual.
Las ideas 1 y 7 se agregan al mismo tablero cuando el monitor funcione.

## Requisitos mínimos (aceptación)

El director abre una URL desde cualquier red, se autentica y ve, para cada corrida activa:
1. **Átomos:** render del último frame del dump, actualizado solo, y el número de átomos.
2. **Energías:** curvas de PotEng, KinEng, TotEng y Temp contra paso o tiempo, tomadas del thermo de
   `log.lammps`. No se exigen computes por átomo en el dump porque las reglas de los scripts mCRA
   prohíben computes extra.
3. **Aviso de performance:**
   - velocidad (pasos por minuto real) medida entre muestras del thermo;
   - alarma si la velocidad cae respecto de la mediana de la corrida;
   - alarma si no aparece salida nueva en N veces el intervalo esperado (corrida colgada);
   - alarma si el job desaparece de `squeue`.
   LAMMPS sólo imprime `Performance:` al cerrar cada `run`, así que no sirve para monitorear en vivo.
4. **Estado de la conexión:** el tablero muestra "sin conexión al clúster" (VPN o SSH caídos) en lugar de datos viejos
   sin aviso.

## Acceso al clúster (estado actual)

- VPN: `openfortivpn` con `sudo`, lanzada a mano desde `~/Documents/sbergamin.sh`. **La contraseña está en
  texto plano en ese script**: conviene moverla a `/etc/openfortivpn/config` (permisos 600) y
  correr la VPN como servicio systemd con reinicio automático. Esa decisión le toca a Santi: requiere sudo y queda
  fuera del repositorio.
- SSH: alias `ssh clementina` con clave en `~/.ssh/config`. Kink trae un cliente SSH propio
  (`core/utilities/io/ssh`, libssh y OpenSSH).

## Arquitectura propuesta

```
Clementina ──VPN+SSH──▶ kink --nogui --monitor <config.json>   (esta PC, servicio)
                          ├─ por corrida: tail de log.lammps, último frame del dump, squeue
                          ├─ pipeline de la corrida (sesión .ovito opcional) → render offscreen PNG
                          ├─ métricas + alarmas → status.json
                          └─ servidor HTTP mínimo, sólo GET y sólo lectura, sobre QTcpServer
                                 ▲
  director (navegador) ──HTTPS── túnel (ver "Exposición")
```

- Servidor sobre `QTcpServer`, propio y sin dependencias nuevas. Qt HttpServer no está instalado
  localmente y agregarlo es un riesgo de entrega (item 5). Sirve sólo `index.html`, `status.json` y los PNG
  generados, nunca rutas arbitrarias.
- El tablero es una página estática que consulta `status.json` cada pocos segundos.
- Configuración por corrida: alias SSH, ruta del log, ruta o patrón del dump, ID del job de Slurm y sesión `.ovito` opcional.

## Exposición "desde cualquier lado" (decisión abierta de Santi)

| Opción | Director necesita | Seguridad | Costo |
|---|---|---|---|
| A. Cloudflare Tunnel + Cloudflare Access (login por mail) | Sólo el navegador | Alta: nadie sin su mail pasa del borde de Cloudflare | Cuenta Cloudflare + dominio propio |
| B. Tailscale | Instalar la app de Tailscale | Alta: red privada, nada público | Gratis |
| C. Túnel rápido `trycloudflare` + contraseña en Kink | Sólo el navegador | Media: URL pública que cambia en cada reinicio; protege sólo la contraseña | Gratis, sin cuenta |

`cloudflared` ya está instalado (`~/.local/bin/cloudflared`). Nunca puerto abierto en el router ni link sin
autenticación: los datos no están publicados.

## Unidades de trabajo

1. Lector de `log.lammps` (thermo multi-run, columnas variables) + detector de velocidad y bloqueo, con tests sobre logs
   sintéticos (RED/GREEN).
2. Fuente remota: tail del log y último frame del dump por SSH. Manejo de VPN o SSH caídos.
3. Servicio `--monitor`: bucle de muestreo, render offscreen y `status.json`.
4. Servidor HTTP mínimo + página del tablero + autenticación (según la opción elegida).
5. Empaquetado como servicio (systemd en Linux; en Windows queda documentado).
6. Idea 1: eventos en la línea de tiempo del tablero y de la GUI.
7. Idea 7: genealogía visual de defectos.

## Decisiones abiertas

- [ ] Exposición: A, B o C.
- [ ] Corridas a monitorear: rutas de log, dump y job en Clementina.
- [ ] VPN como servicio y contraseña fuera del script (Santi, requiere sudo).

## Estado

- 2026-12-05: plan escrito. Sin código.
