# Jugar por internet / Playing over the internet (sc3mp)

[Español](#español) | [English](#english)

---

## Español

### 1. Lo que necesitan todos

- El mismo juego (SimCity 3000 Unlimited, la misma versión para todos: GOG o Steam) y **el mismo paquete de mods**, con las mismas opciones. Si algo no
  coincide, el anfitrión rechaza la conexión y dice qué archivo o qué opción es distinta.
- sc3perf.dll instalado (el multijugador lo necesita).
- Una ciudad cargada antes de unirse (cualquiera: al empezar, todos reciben la ciudad del anfitrión).

### 2. En la misma casa (misma red)

1. El anfitrión abre **Multijugador** (botón del globo o Preferencias > Opciones de mods > Multijugador) y pulsa
   **Hospedar**. La línea de abajo muestra **"En tu red: 192.168.x.x puerto 30300"**.
2. Los demás escriben esa dirección y ese puerto y pulsan **Unirse**.
3. Cuando están todos, el anfitrión pulsa **Empezar**.

### 3. Por internet

Uno de ustedes hospeda y los demás se conectan a la dirección pública de su router. Elijan como anfitrión a quien tenga
la mejor conexión (cable mejor que Wi-Fi) y un router donde se pueda abrir un puerto.

#### 3.1 El anfitrión abre el puerto (lo fácil: UPnP)

1. En **Multijugador**, pulsa **Abrir puerto**. El juego le pide al router de tu casa que mande el puerto TCP 30300 a tu
   PC (UPnP o NAT-PMP). Nada sale de tu red: el juego solo habla con tu router.
2. Pulsa **Hospedar** (o al revés: si ya hospedabas, el puerto se abre al pulsar el botón). Mira las dos líneas bajo el
   estado:

| lo que dice | qué significa | qué hacer |
|---|---|---|
| "Puerto 30300 abierto (comprobado)" | el router abrió el puerto y el juego se pudo conectar a sí mismo por la dirección pública | manda la dirección de abajo |
| "Puerto 30300 abierto en el router" | el router abrió el puerto. La prueba desde tu propio PC no se pudo hacer (muchos routers no la permiten) | manda la dirección. La prueba de verdad es que un amigo se una |
| "Para tus amigos: 203.0.113.45  puerto 30300" | tu dirección pública | mándales esos dos datos |
| "El router no tiene UPnP" / "El router no abrió el puerto" | tu router no acepta pedidos automáticos (o el UPnP está apagado en su configuración) | abre el puerto a mano (3.2) o activa UPnP en el router |
| "El puerto 30300 ya está en uso" | otro equipo de tu casa ya usa ese puerto | escribe otro puerto (por ejemplo 30301) en el campo Puerto y hospeda de nuevo. Tus amigos usan el mismo número |
| "Doble router (doble NAT)" | tu router está detrás de otro (por ejemplo el módem del proveedor) | abre el puerto también en el primero, o pon el módem del proveedor en modo puente |
| "Tu proveedor usa CGNAT" | tu proveedor comparte una dirección pública entre muchos clientes: desde fuera no se puede entrar | que hospede otro jugador, o usen una VPN (3.5) |

3. El juego quita el puerto del router cuando terminas la partida, cuando pulsas **Cerrar puerto** y cuando cierras el
   juego. La opción queda guardada (sc3mp.ini, `[net] upnp=1`): la próxima vez que hospedes, el puerto se abre solo.

#### 3.2 Abrir el puerto a mano (si el router no tiene UPnP)

1. Averigua la dirección de tu PC en tu red: el juego la muestra al hospedar ("En tu red: 192.168.x.x"). Conviene que no
   cambie: en el router, busca "Reserva DHCP" / "IP fija" / "Address reservation" y fíjala para tu PC.
2. Entra a la página del router (casi siempre la dirección de la puerta de enlace: 192.168.0.1 o
   192.168.1.1. Usuario y clave suelen estar en una etiqueta del router).
3. Busca "Reenvío de puertos", "Port forwarding", "Servidor virtual", "NAT" o "Aplicaciones".
4. Crea una regla: protocolo **TCP**, puerto externo **30300**, puerto interno **30300**, dirección interna = la de tu PC.
   Guarda.
5. Tu dirección pública: la página principal del router la muestra como "Dirección IP WAN" / "Internet IP". Si empieza
   con 100.64 a 100.127, o con 10., 172.16-31. o 192.168., estás detrás de CGNAT o de otro router (ver la tabla de arriba).

#### 3.3 Firewall de Windows

La primera vez que pulsas **Hospedar**, Windows pregunta si SimCity 3000 puede recibir conexiones. Marca **Redes privadas**
(y también **Redes públicas** si tu red de casa figura como pública) y pulsa **Permitir**. El juego nunca cambia el
firewall por su cuenta.

Si pulsaste Cancelar: Seguridad de Windows > Firewall y protección de red > Permitir una aplicación a través del firewall
> Cambiar la configuración > busca **SC3U.exe** (si hay dos filas, en las dos) y marca Privada y Pública. Si usas otro
antivirus con firewall propio, permite SC3U.exe ahí.

#### 3.4 Lo que le mandas a un amigo

- Tu dirección pública y el puerto: por ejemplo `203.0.113.45` y `30300`.
- Que tenga el mismo paquete de mods.
- La dirección pública puede cambiar (muchos proveedores la cambian cada tanto). Revísala cada vez que hospedes.

El amigo: abre una ciudad, **Multijugador**, escribe la dirección en **Dirección**, el número en **Puerto**, su nombre, y
pulsa **Unirse**.

#### 3.5 Si nadie puede abrir un puerto (CGNAT en todos)

- Que hospede quien sí pueda: basta con uno.
- Una VPN de juego (Tailscale, ZeroTier, Radmin VPN): todos instalan el mismo programa y entran a la misma red. Luego el
  anfitrión hospeda y los demás se unen a la dirección de la VPN del anfitrión (la muestra el programa, por ejemplo
  100.x.y.z en Tailscale), como si estuvieran en la misma casa.
- Pedirle al proveedor una IP pública (algunos la dan gratis si se la piden, otros la cobran).

### 4. Problemas

| mensaje o síntoma | causa probable | qué hacer |
|---|---|---|
| "El anfitrión no contesta en el puerto 30300..." | el puerto no está abierto, el firewall bloquea, o la dirección es la equivocada (por ejemplo la de su red, 192.168..., en vez de la pública) | el anfitrión revisa 3.1 a 3.3. Desde fuera de su casa hay que usar la dirección pública |
| "En esa dirección nadie hospeda en el puerto 30300" | la dirección llega a la PC, pero nadie hospeda en ese puerto | el anfitrión tiene que pulsar Hospedar antes. Revisen que el número de puerto sea el mismo |
| "El anfitrión rechazó la conexión: X.DLL no es igual..." | paquetes de mods distintos | instalen el mismo paquete. El mensaje dice qué archivo |
| desde la casa del anfitrión, unirse con la dirección pública no funciona | muchos routers no dejan usar la dirección pública desde adentro | en la misma casa usen la dirección de la red (192.168...) |
| la ciudad avanza a tirones | conexión lenta o con cortes | el juego espera a todos en cada día: miren la columna de ping. Hasta unos 480 ms de ping la partida va a velocidad normal. Con más, el anfitrión elige solo un retraso de órdenes mayor al empezar. Eviten descargas durante la partida y prefieran cable |
| las órdenes tardan en aparecer | el retraso de órdenes (2 días de juego por defecto, más con ping alto) | es normal: así todos aplican lo mismo el mismo día. En pausa las órdenes se aplican enseguida |
| se cortó un jugador | conexión caída | puede volver a unirse con el mismo nombre: recibe la ciudad actual |

### 5. Seguridad

- Con el puerto abierto, desde internet solo se llega al juego, y solo mientras hospedas. El juego quita la regla del
  router al terminar.
- Los datos de la partida (nombres, chat, la ciudad) viajan sin cifrar. No escriban en el chat nada que no dirían en
  público.
- Compartan su dirección pública solo con quienes van a jugar.

---

## English

### 1. What everyone needs

- The same game (SimCity 3000 Unlimited, the same version for everyone: GOG or Steam) and **the same mod bundle**, with the same options. If anything
  differs, the host refuses the connection and names the file or option that differs.
- sc3perf.dll installed (multiplayer needs it).
- A city loaded before joining (any city: at Start everyone gets the host's city).

### 2. In the same house (same network)

1. The host opens **Multiplayer** (the globe button, or Preferences > Mod options > Multiplayer) and clicks **Host**.
   The line below shows **"On your network: 192.168.x.x port 30300"**.
2. The others type that address and port and click **Join**.
3. When everyone is in, the host clicks **Start**.

### 3. Over the internet

One player hosts and the others connect to the public address of that player's router. Pick as host whoever has the best
connection (cable beats Wi-Fi) and a router where a port can be opened.

#### 3.1 The host opens the port (the easy way: UPnP)

1. In **Multiplayer**, click **Open port**. The game asks your home router to send TCP port 30300 to your PC (UPnP or
   NAT-PMP). Nothing leaves your network: the game only talks to your router.
2. Click **Host** (or the other way round: if you are already hosting, the port opens when you click the button). Read
   the two lines under the status:

| what it says | what it means | what to do |
|---|---|---|
| "Port 30300 open (checked)" | the router opened the port and the game reached itself through the public address | send the address below |
| "Port 30300 open on the router" | the router opened the port. The check from your own PC could not be done (many routers do not allow it) | send the address. A friend joining is the real test |
| "For your friends: 203.0.113.45  port 30300" | your public address | send them both |
| "The router has no UPnP" / "The router did not open the port" | your router does not take automatic requests (or UPnP is off in its settings) | open the port by hand (3.2) or turn UPnP on in the router |
| "Port 30300 is already taken" | another device in your house already uses that port | type another port (for example 30301) in the Port field and host again. Your friends use the same number |
| "Two routers (double NAT)" | your router sits behind another one (for example the ISP's modem) | open the port on the first one too, or put the ISP's modem in bridge mode |
| "Your ISP uses CGNAT" | your ISP shares one public address among many customers: nobody outside can connect in | let another player host, or use a VPN (3.5) |

3. The game removes the port from the router when the session ends, when you click **Close port** and when you close
   the game. The option is kept (sc3mp.ini, `[net] upnp=1`): next time you host, the port opens by itself.

#### 3.2 Opening the port by hand (router without UPnP)

1. Find your PC's address on your network: the game shows it when you host ("On your network: 192.168.x.x"). It should
   not change: in the router look for "DHCP reservation" / "Address reservation" / "Static IP" and fix it for your PC.
2. Open the router's page (almost always the gateway address: 192.168.0.1 or 192.168.1.1. User and
   password are often on a sticker on the router).
3. Look for "Port forwarding", "Virtual server", "NAT" or "Applications".
4. Add a rule: protocol **TCP**, external port **30300**, internal port **30300**, internal address = your PC's. Save.
5. Your public address: the router's main page shows it as "WAN IP" / "Internet IP". If it starts with 100.64 to
   100.127, or with 10., 172.16-31. or 192.168., you are behind CGNAT or another router (see the table above).

#### 3.3 Windows Firewall

The first time you click **Host**, Windows asks whether SimCity 3000 may receive connections. Tick **Private networks**
(and **Public networks** too if your home network is set as public) and click **Allow**. The game never changes the
firewall by itself.

If you clicked Cancel: Windows Security > Firewall & network protection > Allow an app through firewall > Change
settings > find **SC3U.exe** (if there are two rows, both) and tick Private and Public. If another antivirus brings its
own firewall, allow SC3U.exe there.

#### 3.4 What to send a friend

- Your public address and the port: for example `203.0.113.45` and `30300`.
- That they need the same mod bundle.
- The public address can change (many ISPs change it now and then). Check it each time you host.

The friend: open a city, **Multiplayer**, type the address in **Address**, the number in **Port**, their name, and click
**Join**.

#### 3.5 If nobody can open a port (CGNAT for everyone)

- Let whoever can host: one is enough.
- A gaming VPN (Tailscale, ZeroTier, Radmin VPN): everyone installs the same program and joins the same network. Then
  the host hosts and the others join the host's VPN address (the program shows it, for example 100.x.y.z in Tailscale),
  as if you were in the same house.
- Ask your ISP for a public IP (some give it for free on request, others charge for it).

### 4. Troubleshooting

| message or symptom | likely cause | what to do |
|---|---|---|
| "The host does not answer on port 30300..." | the port is not open, the firewall blocks it, or the address is wrong (for example the home network one, 192.168..., instead of the public one) | the host checks 3.1 to 3.3. From outside the host's house you need the public address |
| "Nobody is hosting on port 30300 at that address" | the address reaches the PC but nobody hosts on that port | the host must click Host first. Check that the port number is the same |
| "The host refused the connection: X.DLL differs..." | different mod bundles | install the same bundle. The message names the file |
| from the host's house, joining with the public address fails | many routers do not let you use the public address from inside | in the same house use the network address (192.168...) |
| the city moves in jerks | slow or unstable connection | the game waits for everyone every day: watch the ping column. Up to about 480 ms of ping the session runs at normal speed. With more, the host picks a longer order delay by itself at Start. Avoid downloads during the session and prefer cable |
| actions take a moment to show up | the order delay (2 game days by default, more with a high ping) | normal: that way everyone applies the same action on the same day. While paused, actions apply at once |
| a player dropped | lost connection | they can join again with the same name and get the current city |

### 5. Safety

- With the port open, the internet reaches only the game, and only while you host. The game removes the router rule
  when you finish.
- Session data (names, chat, the city) travels unencrypted. Do not write anything in the chat you would not say in
  public.
- Share your public address only with the people you play with.
