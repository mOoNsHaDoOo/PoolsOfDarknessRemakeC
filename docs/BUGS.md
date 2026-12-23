# Bug e stranezze del gioco originale

Il C ricostruisce il programma originale istruzione per istruzione, quindi
ne conserva anche gli errori. Questo elenco raccoglie quelli trovati
durante la ricostruzione: le note "sic" dei sorgenti (`grep -n -w -i sic
src/*.c include/*.h`), le altre stranezze descritte nei commenti delle
funzioni e i risultati dell'analisi statica (`tools/clang_analyze.sh`, in
fondo). Per ognuno: che cosa succede nel gioco, quando, e dove (funzione e
file).

Legenda:

* **[visibile]**: il giocatore può accorgersene (regole diverse da quelle
  previste, messaggi o disegni sbagliati, blocchi);
* **[raro]**: visibile solo in condizioni insolite o mai raggiunte dal
  gioco così com'è (dati, chiamate o combinazioni che non si presentano);
* **[interno]**: senza effetti per chi gioca (un valore scritto e mai letto,
  una lettura innocua, memoria non liberata).

Molti casi "leggono un registro mai impostato": la funzione originale usa
un valore rimasto in un registro del processore dalla funzione che l'ha
chiamata. Il C lo riproduce con `getreg()` e l'esito dipende da chi chiama.
Su Amiga la lettura dell'indirizzo 0 (un puntatore nullo) non blocca la
macchina: legge la memoria bassa, di solito zeri.

**Versione corretta.** `make fixed` compila `build/pod_fixed` con l'opzione
`POD_FIX_BUGS`: i bug **[visibile]** e **[raro]** segnati qui sotto con
"Corretto con `POD_FIX_BUGS`" sono corretti dentro `#ifdef POD_FIX_BUGS
... #else (codice originale) #endif`, e la compilazione normale (`make`,
`build/pod`) resta identica all'originale byte per byte. Gli [interno] non
sono toccati. Le correzioni sono compilate e il gioco corretto si avvia in
FS-UAE, ma non sono state provate giocando; `tools/fixtest.py`
(`docs/DIFFTEST.md`) le prova in emulatore, chiamando le funzioni con lo
stato che fa scattare ogni bug: tutte tranne `ComputeHealTime`, che non ha
effetti visibili (il tempo ripetuto non supera mai il più lungo).

## Combattimento

* **[visibile] L'evocazione di creature può bloccare il gioco.** Gli
  incantesimi che evocano creature provano a turno le otto caselle intorno
  a ogni combattente; se una di queste è fuori dalla mappa la direzione non
  avanza e la stessa casella viene riprovata all'infinito. Succede quando
  il combattente di riferimento è sul bordo della mappa.
  `SpellSummon`, `src/spell_summon.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Le linee e i coni di incantesimo saltano dei bersagli.**
  Mentre raccoglie i combattenti lungo la linea, il controllo dei doppioni
  non si azzera da una casella all'altra: dopo il primo combattente
  incontrato due volte (una creatura grande occupa più caselle) nessun
  altro viene aggiunto. `FindConeTargets`, `src/cast_spell.c`. Corretto
  con `POD_FIX_BUGS`.
* **[visibile] Un incantesimo a contatto mancato annulla il danno anche
  per i bersagli successivi.** Il tiro per colpire fallito azzera il danno
  una volta per tutte e conta come tiro salvezza riuscito.
  `ApplySpellToTargets`, `src/spell_targets.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Le creature controllate dal computer non evitano la nube
  maleodorante.** Il test sull'immunità al veleno è scritto in modo da dare
  sempre 0, quindi il costo extra che dovrebbe tenerle fuori dalla nube non
  si applica mai (per la nube mortale e la barriera di lame invece sì).
  `AiStepDirection`, `src/monster_move.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] I mostri cambiano bersaglio a ogni turno.** Il
  bersaglio del turno precedente viene scartato se è della parte del
  gruppo, cioè sempre per i mostri: il test "posso colpirlo da qui?" non
  riesce mai e si passa a sceglierne uno a caso tra quelli a portata.
  Champions of Krynn e Death Knights of Krynn hanno lo stesso test.
  `MonsterTurn`, `src/monster_turn.c`. Corretto con `POD_FIX_BUGS`.
* **[interno] Bersaglio nullo dopo tre passi bloccati.** Quando un mostro
  resta bloccato per la terza volta, `MonsterMove` gli toglie il bersaglio
  e azzera il movimento senza chiudere il turno; al giro seguente
  `MonsterTurn` legge lo stato del bersaglio attraverso il puntatore nullo
  (memoria bassa). Il bersaglio resta comunque nullo e il turno prosegue
  normalmente. `MonsterTurn`, `src/monster_turn.c`.
* **[interno] Scacciare i non morti sotto il controllo del computer.** Il
  turno finisce comunque, ma il risultato della fine del turno va nella
  variabile globale della risposta al menu di combattimento invece che in
  quella locale. `AiCombatTurn`, `src/ai_combat_turn.c`.
* **[visibile] Nessun colpo a spazzata.** Nelle regole di AD&D e nei Gold
  Box precedenti un guerriero contro creature di meno di un dado vita
  (livello 0) attacca tante creature quanti sono i suoi livelli ("sweeps").
  Il codice c'è ancora (`CombatSweep`, chiamato dal turno dei combattenti
  guidati dal computer), ma il numero di colpi a spazzata del turno
  (`CombatTurn.sweep_attacks`) non viene mai scritto: resta 0 da
  `InitCombatants` e la spazzata non avviene mai (nel codice macchina
  nessuna istruzione scrive quel byte). Champions of Krynn lo impostava
  all'inizio del turno con il livello più alto tra cavaliere, guerriero e
  ranger (1 per chi non è un personaggio o non ha classi da guerriero) e
  lo azzerava dopo il primo attacco normale; Death Knights of Krynn e Pools
  of Darkness hanno perso entrambe le righe. `PrepareCombatTurn`,
  `src/ai_weapons.c`; `ResolveAttack`, `src/resolve_attack.c`. Corretto con
  `POD_FIX_BUGS` come in Champions of Krynn (il livello con `ClassLevel`,
  che conta anche la classe precedente di un umano a doppia classe).
  Anche le chiamate a `CombatSweep` negli attacchi del giocatore (andando
  addosso al nemico e con Aim), che i giochi di Krynn hanno, mancano in
  Pools of Darkness: con la correzione ci sono di nuovo
  (`AttackByMoving`, `src/attack_by_moving.c`; `AimSelectTarget`,
  `src/target_menu.c`).
* **[raro] Il colpo a spazzata con un bersaglio alleato.** Un guerriero con
  attacchi a spazzata che colpisce una creatura debole della propria parte
  (dopo la conferma dell'attacco a un alleato), con abbastanza nemici deboli
  intorno, usa una posizione nella lista mai impostata e scrive l'indice del
  bersaglio in un byte qualsiasi vicino alla lista dei combattenti vicini.
  Nell'originale non succede, perché la spazzata non avviene mai (vedi
  sopra): conta solo con la correzione precedente.
  `CombatSweep`, `src/combat_sweep.c` (trovato dall'analisi statica).
  Corretto con `POD_FIX_BUGS`: se il bersaglio non è tra i combattenti
  della spazzata non si spazza e l'attacco resta normale.
* **[raro] Forza dei nemici con molti punti ferita.** La percentuale dei
  punti ferita rimasti ai nemici (usata dal morale) moltiplica i punti per
  20 in 16 bit: con più di 3276 punti ferita rimasti il prodotto perde il
  riporto e la percentuale è sbagliata (con 3500 punti su 3500 vale 5
  invece di 100), e i mostri fuggono o si arrendono come se fossero
  decimati. Champions of Krynn e Death Knights of Krynn fanno il conto a
  32 bit. `ComputeEnemyStrength`, `src/aim_menu.c`. Corretto con
  `POD_FIX_BUGS`.
* **[raro] Il computer non trova un bersaglio che potrebbe attaccare.**
  Nella scelta del bersaglio i candidati si provano in giro partendo da
  uno a caso, ma dopo averne scartato uno (invisibile, intoccabile per gli
  script...) l'indice del giro è riusato per controllare se ne restano:
  la scansione riparte dal primo e quelli dopo lo scartato possono non
  essere mai provati (con tre candidati e solo il secondo attaccabile,
  partendo dal terzo nessuno viene scelto). I giochi di Krynn fanno fino a
  20 estrazioni a caso. `AiPickTarget`, `src/aim_cursor.c`. Corretto con
  `POD_FIX_BUGS` (un indice a parte: la scansione prosegue).
* **[raro] Morale degli alleati aggiunti al gruppo.** I combattenti dalla
  parte del gruppo che non ne sono membri (alleati aggiunti dagli script)
  e non hanno un morale valido ricevono come morale il numero dei membri
  del gruppo invece del morale dei mostri dell'area, come fanno i giochi
  di Krynn: fuggono o si arrendono appena hanno perso più del doppio del
  numero dei membri in percentuale dei loro punti ferita.
  `InitCombatants`, `src/place_combatants.c`. Corretto con `POD_FIX_BUGS`.
* **[interno] Incantesimi dei personaggi giocanti sotto il computer.** Per
  lanciare incantesimi senza il trucco `MagicOn` il controllo deve essere
  almeno $7F invece di $80 (`CONTROL_NPC`, come nei giochi di Krynn);
  nessun personaggio ha il controllo $7F. `AiTryCast`,
  `src/monster_move.c`.
* **[interno] Ritorno alla parte del gruppo di un combattente furioso.**
  Dopo aver tolto gli effetti di chi va a terra, il controllo "furioso e
  incantato: torna dalla parte del gruppo" non riesce mai, perché
  l'effetto della furia è uno di quelli appena tolti; la sua rimozione
  però riporta già il combattente dalla parte del gruppo. Lo stesso in
  Death Knights of Krynn (in Champions of Krynn l'effetto non è nella
  lista). `DropEffects`, `src/saving_throw.c`.
* **[visibile] Alcune varianti di terreno all'aperto non compaiono mai.**
  Nella scelta casuale del terreno la seconda soglia è controllata due
  volte con lo stesso limite: il ramo che dovrebbe scegliere una delle
  cinque varianti successive non viene mai preso.
  `PlaceWildGroundTile`, `src/combat_terrain.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Angoli di mappa con codici di muro insoliti.** Un codice di muro
  diverso da nessuno, pieno o porta lascia una casella dell'angolo non
  impostata: viene disegnato quello che la funzione chiamante aveva in un
  registro o un byte mai scritto. `CombatBlockNorthWest`,
  `CombatBlockNorthEast`, `src/combat_terrain.c`. Non corretto:
  `CombatWallBetween` dà solo 0, 1 o 3 (l'unione di due codici 0, 1 o 3),
  quindi il caso non si presenta, e non c'è una casella prevista per esso.
* **[visibile] L'IA mira le nubi con limiti diversi.** Nel cercare il centro
  migliore per nube maleodorante e barriera di lame i combattenti
  considerati partono dal limite più stretto, per la nube mortale no.
  `CombatSpellTargets`, `src/combat_spell_targets.c`. Corretto con
  `POD_FIX_BUGS`.
* **[raro] La distanza tra due combattenti sporca i risultati della
  ricerca.** La funzione vorrebbe salvare e ripristinare i risultati della
  ricerca d'area intorno al proprio calcolo, ma copia solo i 4 byte che li
  precedono; i risultati di una ricerca in corso vengono sovrascritti. Se il
  bersaglio non viene trovato si usa la distanza dell'ultimo combattente
  della lista. `CombatantDistance`, `src/combatants_near.c`. Corretto con
  `POD_FIX_BUGS`: si salvano e si ripristinano i risultati e il loro
  numero, come fanno Champions of Krynn e Death Knights of Krynn; il
  bersaglio non trovato no (non c'è una distanza prevista).
* **[raro] Fulmine di lunghezza zero.** Il fulmine ricorda l'ultima casella
  dentro la mappa in due registri mai impostati quando la linea non ha
  lunghezza. `LightningBoltPath`, `src/lightning_bolt_path.c`. Corretto
  con `POD_FIX_BUGS` (si parte dalla casella mirata).
* **[raro] Direzione di passo indefinita.** Quando lo schema di deviazione
  del passo è fuori dall'intervallo previsto, la direzione è quella rimasta
  in un registro della funzione chiamante. `MonsterMove`,
  `src/monster_move.c`. Corretto con `POD_FIX_BUGS` (si va dritti).
* **[interno] Ricerche d'area con valori indefiniti.** Con una direzione di
  sguardo oltre 8 il test "davanti" restituisce un registro del chiamante;
  la coppia di caselle migliore di un combattente visto solo da 255 o più
  parte dai registri del chiamante. `InFrontArc`, `FindInArea`,
  `src/find_in_area.c`.
* **[interno] Animazione della fionda senza arma.** Prima di risolvere
  l'attacco si controlla se l'arma impugnata è una fionda senza verificare
  che ci sia un'arma: un attaccante a mani nude legge la memoria bassa.
  `AttackTarget`, `src/resolve_attack.c`.
* **[interno] Il gestore della nausea riceve l'effetto sbagliato.** Nella
  nube maleodorante il gestore dell'effetto riceve il puntatore all'effetto
  di impotenza invece di quello appena trovato; il gestore non lo usa.
  `CheckCombatantInCloud`, `src/effect_events.c`.
* **[interno] Uscita dal combattimento.** Poiché la fine del turno
  restituisce sempre 1, chi lascia la mappa perde sempre anche gli effetti
  che richiedono di essere coscienti. `LeaveCombat`, `src/saving_throw.c`.
* **[interno] A fine combattimento si azzerano solo 4 dei 6 indicatori di
  confronto degli script.** `EndCombat`, `src/treasure_menu.c`.
* **[visibile] Esperienza del chierico.** Il bonus del 10% per la saggezza
  alta scatta da 15 invece che da 16 (come già in Champions of Krynn e
  Death Knights of Krynn). `AwardExperience`,
  `src/combat_outcome.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Bottino impilato male.** Nel decidere se due oggetti del
  bottino sono uguali, cariche e incantesimi dell'altro oggetto sono
  confrontati con se stessi: conta solo che abbiano al massimo una carica,
  e oggetti diversi per incantesimi o cariche possono finire nella stessa
  pila. `StackTreasureItem`, `src/combat_outcome.c`. Corretto con
  `POD_FIX_BUGS`.
* **[raro] Gruppo sconfitto.** Quando tutto il gruppo è perduto, il ciclo
  che rimuove i membri legge il membro successivo da quello appena
  rimosso (come in Death Knights of Krynn). `CheckCombatOutcome`,
  `src/combat_outcome.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Demo: bottino moltiplicato.** Nella demo bottino ed esperienza
  vengono raccolti una volta per ogni membro ancora in piedi, e le monete
  dei mostri si sommano al fondo comune ogni volta (lo stesso ciclo è in
  Death Knights of Krynn; Champions of Krynn non ha la demo). `CheckCombatOutcome`,
  `src/combat_outcome.c`. Corretto con `POD_FIX_BUGS` (una volta sola,
  come fuori dalla demo).

## Incantesimi ed effetti

* **[visibile] Parola del potere stordire può stordire per sempre.** Un
  bersaglio con più di 90 punti ferita, oppure con esattamente 0 o 25 (il
  25 manca dalla tabella), riceve comunque l'effetto con durata 0, che per
  lo scorrere del tempo significa "permanente". `SpellPowerWordStun`,
  `src/spell_power_word_stun.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Probabilità di dissolvere una nube.** Quando l'incantatore
  è di livello più basso della nube, la penalità usa il livello
  dell'ultimo effetto esaminato invece di quello della nube.
  `DispelRoll`, `src/spell_dispel_magic.c`. Corretto con `POD_FIX_BUGS`.
  (Lo stesso errore è in Death Knights of Krynn; Champions of Krynn usa il
  livello della nube.)
* **[visibile] La pozione di guarigione superiore cura quanto quella
  normale.** `PotionOfExtraHealing`, `src/potion_extra_healing.c`.
  Corretto con `POD_FIX_BUGS`. (3d8+3, come la pozione di AD&D.)
* **[visibile] Guarigione: messaggio della malattia sempre presente.** Il
  messaggio "malattia curata" compare a ogni lancio, perché la cura delle
  malattie risponde sempre di sì; inoltre la guarigione lascia 1d4 punti
  mancanti e non cura nulla se ne mancano meno di 1d4. `SpellHeal`,
  `src/spell_create_cloud.c`. Il messaggio è corretto con `POD_FIX_BUGS`;
  i punti ferita no: guarire tutto tranne 1d4 è la regola di AD&D.
* **[visibile] Scudo di fuoco freddo.** Il raddoppio del danno da freddo
  dipende da un indicatore che non c'entra (quello del gioco salvato)
  invece che dal tiro salvezza, come fa invece lo scudo caldo.
  `FireShieldColdEffect`, `src/effects_drain.c`. Corretto con
  `POD_FIX_BUGS`.
* **[visibile] Tiri salvezza dei multiclasse.** Il bonus di costituzione
  (da un oggetto o da costituzione 19-25) viene sommato una volta per ogni
  classe del personaggio. `ComputeSavingThrows`, `src/dual_class.c`.
  Corretto con `POD_FIX_BUGS`. (Champions e Death Knights of Krynn hanno lo
  stesso errore, anzi peggiore: il bonus si somma a ognuno degli otto
  passaggi del ciclo delle classi, anche per le classi senza livelli.)
* **[raro] Bonus di costituzione fuori tabella.** Per una costituzione
  fuori da 4..20 il bonus ai tiri salvezza è il valore rimasto in un
  registro del chiamante. `EffectConSaveBonus` (`con_save_bonus`),
  `src/effects_special.c`. Corretto con `POD_FIX_BUGS`: 0 sotto 4, +5
  sopra 20, come nella tabella di AD&D.
* **[raro] Blocca persone senza bersagli o con più di tre.** Il modificatore
  del tiro salvezza è quello rimasto in un registro. `SpellHold`,
  `src/spell_hold.c`. Corretto con `POD_FIX_BUGS` (0, come per tre).
* **[raro] Forza su un personaggio senza classe.** Il dado aggiunto alla
  forza è il valore rimasto in un registro. `SpellStrength`,
  `src/spell_create_cloud.c`. Non corretto: le regole danno il dado solo
  per classe, e per una creatura senza classe non è chiaro quale sia
  previsto (nessuno, o quello dei guerrieri).
* **[interno] Nube per un incantesimo diverso.** Chiamata per un
  incantesimo che non sia nube maleodorante, nube mortale o barriera di
  lame, la funzione prende il numero di parti da un registro e la lista dei
  combattenti può traboccare nello stack; il gioco non lo fa mai.
  `SpellCreateCloud`, `src/spell_create_cloud.c`.
* **[interno] Protezione dal fuoco per chi non è ranger.** Il parametro
  dell'effetto è il livello da ranger del bersaglio, che lì vale sempre 0.
  `SpellProtectionFromFire`, `src/spell_prot_from_fire.c`.
* **[interno] Danno di ritorno.** Se il danno raddoppiato non è positivo
  resta raddoppiato invece di tornare al valore di prima (0 per 2 fa 0).
  `EffectZapAttackers`, `src/effects_charm.c`.
* **[visibile] Gli effetti del primo membro non scadono in campo.**
  Durante il riposo gli effetti a tempo si aggiornano solo se qualche
  membro è segnato, ma la ricerca parte dal secondo: se è segnato solo il
  primo, non succede nulla. `ExpireEffects`, `src/rest_time.c`. Corretto
  con `POD_FIX_BUGS`. (Death Knights of Krynn parte dal primo membro.)

## Accampamento e templi

* **[visibile] "Cura tutti" all'accampamento.** Il ripristino sposta il
  puntatore al contatore invece di diminuire il contatore: dopo il primo
  ripristino il conteggio letto è una parola a caso del chiamante. La cura
  della cecità guarisce il personaggio corrente invece del membro e non
  viene contata. Il conteggio dei morti e dei livelli risucchiati resta
  sempre 0, per lo stesso tipo di errore. Un membro non in buone
  condizioni ripete i tempi di memorizzazione di quello prima di lui
  (questo senza effetti: il tempo ripetuto non supera mai il più lungo).
  `CampFix`, `CountPartyAilments`, `ComputeHealTime`, `src/camp_fix.c`,
  `CampFixParty`, `src/camp_fix_party.c`. Corretto con `POD_FIX_BUGS`.
  (In Death Knights of Krynn, che non ha il ripristino, i contatori sono
  giusti e i morti vengono contati; la cura della cecità sul personaggio
  corrente e i tempi ripetuti ci sono anche lì.)
* **[visibile] Il paladino non cura mai le malattie.** Non viene cercata
  nessuna malattia: il bersaglio risulta sempre sano e, se il giocatore
  insiste, si consuma solo una cura del paladino. `PaladinCureDisease`,
  `src/paladin_cure_disease.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Togli maledizione al tempio.** La condizione è rovesciata:
  l'incantesimo viene lanciato solo se il personaggio non ha oggetti
  maledetti e non è maledetto; chi è maledetto paga e non ottiene nulla.
  `TempleRemoveCurse`, `src/temple_heal.c`. Corretto con `POD_FIX_BUGS`
  (come in Champions e Death Knights of Krynn, dove la condizione è
  quella giusta).
* **[visibile] Cura della cecità al tempio.** Dopo la cura viene stampato
  un testo mai riempito. `TempleCureBlindness`, `src/combat_map.c`.
  Corretto con `POD_FIX_BUGS`. (Il testo è "is cured." della tabella del
  tempio, mai usato.)
* **[visibile] La cura delle malattie al tempio non toglie l'impotenza.**
  La tabella delle quattro malattie (impotenza, malattia, risucchio di
  forza e di punti ferita) è letta dalla seconda alla quinta voce: la
  prima, l'impotenza in cui la malattia lascia il personaggio quando la
  forza o i punti ferita sono finiti, non viene mai cercata né tolta, e la
  quinta è il primo byte della tabella seguente (l'effetto dei serpenti,
  che fuori dal combattimento non c'è). Un personaggio reso impotente
  dalla malattia resta impotente dopo la cura, e uno soltanto impotente
  risulta "non malato". Lo stesso nel ripristino di tutto il gruppo.
  `TempleCureDisease`, `src/combat_map.c`; `FullyRestoreParty`,
  `src/sky_ground.c`. Corretto con `POD_FIX_BUGS` (voci 0..3).
* **[visibile] Guarigione al tempio.** Come l'incantesimo: lascia 1d4
  punti mancanti e non cura nulla se ne mancano meno di 1d4.
  `TempleCureWounds`, `src/temple_cures.c`. Non corretto: guarire tutto
  tranne 1d4 punti è la regola dell'incantesimo in AD&D, e Champions e
  Death Knights of Krynn fanno lo stesso.

## Oggetti, tesori e negozi

* **[visibile] Unire oggetti diversi.** Il comando che riunisce in un
  gruppo gli oggetti uguali di un personaggio ha lo stesso difetto del
  bottino impilato: cariche e incantesimi dell'altro oggetto sono
  confrontati con se stessi, e oggetti che differiscono solo per questi
  possono essere uniti. `JoinItems`, `src/join_items.c`. Corretto con
  `POD_FIX_BUGS`.
* **[visibile] Gioiello tenuto da chi non ha oggetti.** Se dopo la stima si
  sceglie di tenere un gioiello ma il personaggio non porta nessun oggetto,
  il gioiello non gli viene dato e va perso. `AppraiseGems`,
  `src/appraise_gems.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Valore di una gemma fuori tabella.** Un tiro fuori da 1..100
  (impossibile) terrebbe il valore precedente, la prima volta un registro.
  `AppraiseGems`, `src/appraise_gems.c`. Corretto con `POD_FIX_BUGS`
  (il valore parte da 0).
* **[visibile] Lo schermo del negozio dopo "Fondo".** Viene ridisegnato
  solo se l'ultima stima lo aveva chiesto, con un indicatore che può non
  essere mai stato impostato. `ShopMenu`, `src/shop_menu.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Acquisto con l'inventario vuoto.** Un oggetto raggruppabile
  comprato da chi non ha oggetti viene unito a quello che indica un
  registro rimasto dal chiamante. `AddItemToPlayer`,
  `src/shop_buy_menu.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Divisione del denaro.** La parte di un personaggio
  giocante sotto incantamento viene contata ma non data a nessuno, e
  nemmeno lasciata nel fondo: sparisce. `SharePooledMoney`,
  `src/share_pooled_money.c`. Corretto con `POD_FIX_BUGS`. (Lo stesso
  errore è in Champions e Death Knights of Krynn.)
* **[visibile] Pergamene in un fascio.** Per un contenitore il controllo
  guarda i segni del contenitore stesso invece di quelli degli oggetti
  dentro: la domanda "va bene perderlo?" per un fascio non viene mai fatta
  e il fascio può essere lasciato o venduto senza avviso.
  `AskLoseScrollSpells`, `src/character_view_menu.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Individua magia tra i tesori.** L'incantesimo ricordato per la
  voce "individua" non si azzera tra un giro e l'altro e all'inizio è un
  registro del chiamante; la voce è disabilitata ma la risposta non viene
  controllata. `TreasureMenu`, `src/treasure_menu.c`. Corretto con
  `POD_FIX_BUGS` (l'incantesimo si lancia solo se trovato nel giro).
* **[interno] Lista delle monete non liberata** uscendo dal menu per
  prendere denaro (anche in Death Knights of Krynn). `TakeMoney`,
  `src/take_money.c`.
* **[interno] Tipo di moneta sconosciuto.** Per una lettera non prevista
  il risultato è un registro del chiamante. `ParseCoinType`,
  `src/parse_coin_type.c`.
* **[interno] Spazio per le monete.** Quando tutte le monete entrano il
  numero di quelle che entrano vale 0; il chiamante lo usa solo nel caso
  opposto. `WouldBeOverloaded`, `src/encumbrance.c`.
* **[interno] Messaggi di "non puoi prepararlo" mai usati** (ordine di
  magia, oggetto solo per kender, livello da ladro troppo basso): nulla
  produce quei motivi. `ToggleReadyItem`, `src/toggle_ready_item.c`.
* **[interno] Distruggere un oggetto non posseduto** scriverebbe tramite un
  puntatore nullo; tutti i chiamanti passano un oggetto del proprietario.
  `DestroyItem`, `src/combat_display.c`.

## Personaggi, creazione e addestramento

* **[visibile] Perdere la classe di mago cancella gli incantesimi
  sbagliati.** L'incantesimo n è nel bit (n-1); la funzione cancella il bit
  n, cioè l'incantesimo successivo. `ForgetMageSpells`,
  `src/encumbrance.c`. Corretto con `POD_FIX_BUGS`.
* **[visibile] Addestramento dei multiclasse.** Nel primo dei due confronti
  per scegliere la classe che guadagna un livello in più, il livello usato
  per tutte le classi è quello dell'ultima classe del ciclo precedente.
  `TrainCharacter`, `src/train_character.c`. Corretto con `POD_FIX_BUGS`.
  (Champions e Death Knights of Krynn hanno solo questo confronto, con lo
  stesso errore; Pools of Darkness ha aggiunto il secondo, giusto.)
* **[visibile] Equipaggiamento iniziale.** Il numero di oggetti del
  personaggio viene fissato a 3 qualunque cosa sia stata data, e per le
  voci vuote del corredo viene comunque allocato un oggetto.
  `GiveStartingEquipment`, `src/starting_items.c`. Corretto con `POD_FIX_BUGS`.
  (Anche Death Knights of Krynn fissa il numero, a 2 o 3, e alloca gli
  oggetti delle voci vuote.)
* **[visibile] Saggezza minima dei chierici multiclasse.** Il minimo di 13
  per le classi da chierico/guerriero a chierico/ladro non si applica mai:
  i due limiti del test sono scambiati e nessuna classe li soddisfa
  insieme, quindi un chierico multiclasse può nascere con saggezza da 9 a
  12. Champions e Death Knights of Krynn hanno il test giusto.
  `ApplyAbilityLimits`, `src/new_character.c`. Corretto con
  `POD_FIX_BUGS`.
* **[interno] Parola segreta di modifica.** Il personaggio dovrebbe poter
  essere modificato anche con una parola sulla riga di comando, ma si
  confrontano gli indirizzi dei testi invece dei testi: non funziona mai.
  `ModifyCharacter`, `src/modify_character.c`.
* **[raro] Risucchio di livelli su un personaggio senza livelli.** La
  classe non viene impostata e si usa un registro del chiamante.
  `DrainLevels`, `src/drain_levels.c`. Corretto con `POD_FIX_BUGS`: senza
  livelli il risucchio si ferma e il personaggio è perduto, come prima.
* **[visibile] Risucchio di livelli a parità di livello.** Quando due
  classi hanno lo stesso livello, più alto delle altre, il livello viene
  tolto a quella che ha bisogno di meno esperienza per quel livello; Death
  Knights of Krynn lo toglie a quella che ne richiede di più (il confronto
  è rovesciato). `DrainLevels`, `src/drain_levels.c`. Corretto con
  `POD_FIX_BUGS` come in Death Knights of Krynn.
* **[visibile] Punti ferita di un livello oltre i dadi vita.** Quando più
  classi salgono (o scendono) di livello insieme, una classe già oltre i
  suoi dadi vita (ladro dall'11°, mago dal 12°, ...) assegna i suoi punti
  fissi invece di sommarli: i punti tirati per le classi che la precedono
  (chierico, guerriero, paladino, ranger prima del mago e del ladro) vanno
  persi. Per esempio un mezzelfo guerriero/ladro che sale insieme
  all'8° livello da guerriero e all'11° da ladro guadagna solo i 2 punti
  fissi del ladro (divisi per le due classi) invece del tiro del guerriero
  più quei 2 punti. Champions e Death Knights of Krynn
  hanno lo stesso errore. `AdjustLevelHitPoints`, `src/list_box.c`.
  Corretto con `POD_FIX_BUGS`: i punti fissi si sommano a quelli tirati.
* **[interno] Aggiunta di personaggi al gruppo.** Il primo controllo del
  ciclo legge il numero di personaggi giocanti da un registro mai
  impostato. `AddCharacterMenu`, `src/add_character_menu.c`.
* **[visibile] Personaggio rifiutato segnato come membro.** Nella lista
  dei personaggi da aggiungere quello scelto viene segnato con "*" prima
  dei controlli, e il segno resta quando viene rifiutato (un quarto
  ranger, un PNG con il gruppo pieno): la lista lo mostra come membro del
  gruppo e non si può più sceglierlo. Champions e Death Knights of Krynn
  tolgono il segno. `AddCharacterMenu`, `src/add_character_menu.c`.
  Corretto con `POD_FIX_BUGS`.
* **[interno] Personaggio rifiutato.** Viene liberato solo il suo record,
  non i suoi oggetti e i suoi effetti (come in Champions e Death Knights
  of Krynn); il controllo "è già nel gruppo?" confronta il record appena
  caricato con i membri e non è mai vero (i giochi di Krynn confrontano i
  nomi): i membri non si possono scegliere solo grazie al loro segno "*".
  `AddCharacterMenu`, `src/add_character_menu.c`.
* **[raro] Punti ferita di base dopo la modifica.** Confermando la modifica
  di un personaggio i bonus di costituzione delle sue classi vengono
  sommati in un byte e divisi senza segno: con costituzione 6 o meno (bonus
  negativo) e due o tre classi la media è sbagliata (-2 su due classi dà
  127 invece di -1) e i punti ferita di base, usati quando la costituzione
  cambia (per esempio dopo una resurrezione), diventano assurdi. Death
  Knights of Krynn somma con segno. `CommitModifyCharacter`,
  `src/modify_stats.c`. Corretto con `POD_FIX_BUGS`.
* **[interno] Protezione dalla copia disattivata.** La parola del diario
  viene confrontata con se stessa: qualunque risposta va bene al primo
  tentativo. `JournalWordCheck`, `src/journal_word_check.c`.

## Interfaccia

* **[visibile] Tasti del suono e della musica nel menu del gruppo.**
  Mentre ci sono tasti in coda si tiene l'ultimo, ma i tasti del suono e
  della musica agiscono subito, anche ogni volta che vengono visti nel
  ciclo. `PartyMenuKeyHandler`, `src/party_menu_key_handler.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Colore della richiesta di un numero.** L'argomento del colore
  manca nella chiamata ed è quello che si trova sullo stack.
  `InputNumberField`, `src/text_input.c`. Corretto con `POD_FIX_BUGS`
  (la coppia di colori, come in `InputTextLine`).
* **[raro] Barra dei menu senza parole.** Con una barra vuota il primo
  puntatore alle parole è nullo e si legge il byte all'indirizzo 0.
  `AddMenuBarGadgets`, `src/menu_bar.c` (trovato dall'analisi statica).
  Corretto con `POD_FIX_BUGS`.
* **[interno] Modalità di menu 8.** Il ridisegno della barra viene evitato
  in una modalità che nessun menu imposta (quello di modifica, a cui era
  destinato, usa la 10). `PrepareMenuBar`, `src/menu_bar.c`.
* **[interno] Attese dei menu.** Con un'immagine animata un'attesa più
  lunga di 30 tick non scade mai; nei menu non animati gli orologi restano
  non impostati. `WaitMenuEvent`, `src/menu_choice.c`.
* **[interno] Menu a lista senza lista.** Si azzera la copia locale del
  parametro invece del risultato. `ListMenu`, `src/menu_choice.c`.
* **[interno] Selezione di una lista.** Per una voce non visibile il
  risultato ha il significato opposto (1 cambiata, 0 no) rispetto a una
  voce visibile. `ListBoxSelect`, `src/list_box.c`.
* **[interno] Menu dell'esplorazione.** In un caso non previsto la risposta
  è un registro del chiamante. `ExploreMenu`, `src/explore_menu.c`.
* **[interno] Confronto di prefissi.** Quando il testo è più corto la
  lunghezza da confrontare non è impostata: se il registro vale 0 la
  risposta è sì. `StringStartsWith`, `StringIsPrefix`, `src/pic_file.c`.
* **[interno] Disegno del menu di caricamento.** Un test sempre falso.
  `LoadGameMenu`, `src/load_game_menu.c`.
* **[interno] Riquadro di testo.** La riga inferiore è confrontata con il
  numero di colonne invece che di righe (come in Champions e Death Knights
  of Krynn). `PrintTextBox`, `src/print_text_box.c`.
* **[raro] Ultima lettera sotto il riquadro di testo.** Quando il riquadro
  è pieno l'attesa del tasto e la pulizia vengono saltate se del testo
  resta solo l'ultimo carattere: una parola finale di una lettera, dopo
  una riga che arriva al bordo destro dell'ultima riga, viene stampata
  sulla riga sotto il riquadro. Champions e Death Knights of Krynn
  confrontano con la lunghezza e aspettano. `PrintTextBox`,
  `src/print_text_box.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Quantità oltre 65535.** Il numero scritto dal giocatore viene
  restituito in una parola: con un massimo sopra 65535 (il denaro del
  fondo del gruppo può superarlo) un numero più grande viene troncato a 16
  bit (70000 diventa 4464) e il personaggio prende meno di quanto chiesto
  invece di risultare sovraccarico (anche `ParseTrailingNumberU` somma le
  cifre in una parola). In Death Knights of Krynn anche il massimo è una
  parola, quindi il caso non si presenta. `InputAmount`, `src/input_amount.c`. Corretto
  con `POD_FIX_BUGS` limitando il massimo a 65535: i tre chiamanti tengono
  la quantità in una parola, quindi un numero più grande viene sostituito
  da 65535 come per ogni altro massimo (il resto si prende con un'altra
  scelta).
* **[interno] Segni di punteggiatura.** Un carattere che non è nella lista
  fa leggere l'indirizzo 0. `IsPunctuation`, `src/screen_text.c`.
* **[interno] Gadget.** I tag che dovrebbero cancellare un bit dei flag
  agiscono fuori dal byte e non fanno nulla (`AddUiGadget`,
  `src/add_ui_gadget.c`); i gestori restituiscono una parola ma passano
  avanti tutto il registro (`GadgetDefaultHandler`,
  `src/gadget_handlers.c`; `src/slider.c`); un cursore può arrivare a
  "larghezza" invece di "larghezza - 1" (`SliderHandler`, `src/slider.c`).
* **[interno] Pulsante del joystick.** L'indicatore "premuto" viene
  cancellato prima di essere letto: conta solo lo stato attuale.
  `JoystickButton`, `src/mem_planes.c`.
* **[interno] Puntatore del mouse.** Il controllo "immagine già uguale"
  confronta solo metà dei dati e rinuncia all'aggiornamento solo se la
  prima differenza è nell'ultima parola. `SetPointerImage`,
  `src/console_input.c`.
* **[raro] Grafica.** Un'immagine compressa con meno di 4 piani ne disegna
  comunque 4 (`DrawRLEImage`, `src/image_draw.c`); la mappa dei colori non
  viene riempita sugli altri schermi e resta spazzatura dello stack
  (`TranslateImageColours`, `src/translate_colours.c`); scorrendo verso il
  basso il quinto piano copia le righe sbagliate (`ScrollScreenRows`,
  `src/screen_blit.c`); le immagini di tipo 7 non disegnano nulla
  (`BlitHookNop`, `src/screen_blit.c`); un numero lungo negativo viene
  stampato come una cifra sola (`FormatLongDigits`,
  `src/format_strings.c`). Corretto con `POD_FIX_BUGS` solo l'ultimo
  (`%lu`, `%lx` e `%lo` trattano il valore come senza segno, come per le
  word). Non corretti gli altri: per `DrawRLEImage` non è chiaro quanti
  piani contenga una riga (nello stesso caso la sua lunghezza viene
  quadruplicata); `TranslateImageColours` gira solo su schermi da 8 pixel
  per byte (`PixelByteShift` vale sempre 3); in `ScrollScreenRows` lo
  scorrimento verso il basso è incoerente anche per i primi quattro piani
  e il gioco non lo usa (nessuna lista è larga quanto lo schermo); la
  routine che dovrebbe decomprimere le immagini di tipo 7 è vuota
  nell'originale e il formato non è noto.
* **[interno] Disco di salvataggio.** L'ultimo argomento del menu è un
  registro del chiamante. `CheckSaveDisk`, `src/disk_requests.c`.

## Script (ECL)

* **[visibile] Danno degli script: il tiro salvezza è a rovescio.** Il
  comando DAMAGE con il tiro salvezza, quando colpisce tutto il gruppo o un
  membro a caso, dà metà danno a chi fallisce il tiro e il danno intero a
  chi lo supera (solo con il bit "metà danno", altrimenti niente): con quel
  bit chi si salva prende il doppio di chi fallisce, senza di esso chi
  fallisce prende solo metà danno. Per il personaggio corrente invece chi
  fallisce prende il danno intero e chi si salva la metà (con il bit), come
  vuole la regola; Champions of Krynn e Death Knights of Krynn danno il
  danno intero a chi fallisce. Molte trappole e molti eventi degli script
  usano questi casi. `EclDamage`, `src/ecl_combat.c`. Corretto con
  `POD_FIX_BUGS` come per il personaggio corrente.
* **[raro] Icona del gruppo dopo l'accampamento.** Dopo l'accampamento
  l'icona del gruppo sulla mappa esterna viene disegnata quando l'area non
  è un dungeon *oppure* ha la cornice piena (`full_frame`), invece che
  quando valgono entrambe le condizioni come dopo un combattimento e nei
  giochi di Krynn: accampandosi in un'area esterna senza la mappa (per
  esempio nell'area di partenza) o in un dungeon con `full_frame` rimasto
  a 1, l'icona compare sopra l'immagine. `EclCampMenu`,
  `src/play_finale.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Nome del personaggio scritto da uno script.** Una stringa
  salvata nella variabile $401 (il nome del personaggio corrente) viene
  copiata per intero: con più di 15 caratteri (INPUT STRING ne accetta 40)
  scrive sui campi che seguono il nome. I giochi di Krynn copiano al
  massimo 15 caratteri. Nessuno script del gioco scrive questa variabile.
  `EclWriteStringVar`, `src/ecl_variables.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] ADD NPC con il gruppo al completo.** Se il gruppo è già al
  completo il PNG non viene aggiunto, ma il byte di controllo previsto per
  lui va al personaggio corrente, che diventa un PNG guidato dal computer.
  Gli script non controllano il numero dei membri prima di ADD NPC.
  Champions of Krynn e Death Knights of Krynn hanno lo stesso errore.
  `EclAddNpc`, `src/play_finale.c`. Corretto con `POD_FIX_BUGS`: con il
  gruppo al completo il personaggio corrente non viene toccato.
* **[visibile] ROB: la probabilità ridotta resta.** Il furto di oggetti
  riduce la probabilità di perdere un oggetto pesante (-50 oltre peso 24,
  -90 oltre 255), ma la riduzione resta anche per tutti gli oggetti che
  seguono. Lo stesso in Death Knights of Krynn. `RobItems`,
  `src/ecl_misc.c`. Corretto con `POD_FIX_BUGS`: la riduzione vale solo
  per l'oggetto pesante.
* **[raro] Divisioni per zero.** DIVIDE con divisore 0 (`EclArithmetic`,
  `src/ecl_monsters.c`) e ADD EXPERIENCE per un membro in piedi senza
  livelli in nessuna classe (`EclAddExperience`,
  `src/ecl_add_experience.c`) fermano la macchina con l'eccezione del
  68000. Gli script del gioco dividono solo per 2. Champions of Krynn e
  Death Knights of Krynn hanno la stessa divisione. Corretto con
  `POD_FIX_BUGS`: DIVIDE per 0 dà 0 (resto 0), ADD EXPERIENCE salta il
  membro senza livelli.
* **[interno] Indicatori di confronto.** COMPARE AND, GET YES/NO
  (`EclCompareAnd`, `src/ecl_menus.c`; `EclGetYesNo`,
  `src/adventure_loop.c`) e l'avvio di un'area (`EclStartArea`,
  `src/starting_items.c`) azzerano solo 4 dei 6 indicatori del confronto:
  IF <= e IF >= vedono ancora l'ultimo COMPARE (i giochi di Krynn li
  azzerano tutti). In COMPARE AND due stringhe non sono mai uguali (Death
  Knights of Krynn le confronta). Nessuno script del gioco usa questi casi.
* **[interno] Tipi delle variabili.** FIND NPC ($37, cerca un PNG nel
  gruppo) scrive la variabile con il tipo del primo operando; GETTABLE legge la tabella con il tipo del
  terzo, SAVETABLE la scrive con quello del primo (come in Death Knights
  of Krynn). `EclFindNpc`,
  `src/adventure_loop.c`; `EclGetTable`, `EclSaveTable`,
  `src/ecl_menus.c`.
* **[interno] Variabili dell'area.** All'avvio di un'area la stessa
  condizione "partita appena caricata" è controllata due volte.
  `EclStartArea`, `src/starting_items.c`.
* **[interno] Muro in una direzione dispari.** Il tipo di muro per una
  direzione dispari è quello rimasto in un registro del chiamante (lo
  stesso in Death Knights of Krynn); succede solo sulla mappa esterna,
  con il gruppo rivolto in diagonale, dove il muro di fronte non conta.
  `WallType`, `src/draw_3d_view.c`.

## File e salvataggi

* **[visibile] Salvataggio fallito considerato riuscito.** Se la scrittura
  del salvataggio non riesce e il giocatore sceglie di uscire dal menu
  "riprova/esci", la funzione restituisce lo stesso valore di un
  salvataggio riuscito: la partita viene segnata come salvata (uscendo dal
  gioco non c'è l'avviso "partita non salvata") e il deposito viene
  copiato nello slot. Champions e Death Knights of Krynn controllano lo
  spazio sul disco e non segnano la partita come salvata.
  `RetryFileAccess`, `src/retry_file_access.c`; `ChooseSaveSlot`,
  `src/write_save_game.c`. Corretto con `POD_FIX_BUGS` (uscire dà 0).
* **[visibile] Salvataggio con il gruppo completo.** I personaggi vengono
  scritti solo finché il numero dei membri è sotto 8: con un gruppo di 8
  il file non contiene nessun personaggio. `WriteSaveGame`,
  `src/write_save_game.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Caricamento di personaggi con errori.** Leggendo un personaggio
  con un fascio di pergamene un errore di lettura viene dimenticato
  (`ReadImportCharacter`, `src/read_import_character.c`); il membro letto
  quando avviene un errore viene trattato come gli altri prima di
  rimuovere tutto il gruppo (`ReadImportParty`,
  `src/read_import_party.c`); restituendo gli oggetti dopo un errore, le
  pergamene di un fascio sono contate con la quantità dell'ultimo oggetto
  del deposito (`ReadCharacterFile`, `src/read_character_file.c`).
  Corretto con `POD_FIX_BUGS`: l'errore resta, il membro letto male non
  entra nel gruppo (viene liberato il suo record, le sue liste possono
  finire in puntatori presi dal file) e le pergamene sono contate con la
  quantità del fascio.
* **[raro] Scelta del salvataggio.** Un tasto diverso da Esc nel primo menu
  prosegue con l'estensione lasciata in un registro dal chiamante.
  `LoadGameFromWhere`, `src/load_game_from_where.c`. Corretto con
  `POD_FIX_BUGS` (ogni altro tasto esce, come Esc).
* **[raro] Tabella di decodifica.** Se il buffer esiste già la dimensione
  non viene calcolata e si leggono tanti byte quanti ne indica un
  registro. `ReadDecodeTable`, `src/text_library.c`. Corretto con
  `POD_FIX_BUGS`.
* **[interno] Archivi GLIB.** Quando un convertitore cambia la dimensione di
  una voce si correggono gli offset ma non la dimensione dell'archivio
  nell'intestazione (`GlibReadItem`, `src/glib_read_item.c`); con un indice
  non valido inserimento, ridimensionamento e cancellazione mostrano
  l'errore e proseguono con una posizione mai impostata (`GlibInsertItem`,
  `src/glib_insert.c`; `GlibResizeItem`, `src/glib_resize_item.c`;
  `GlibDeleteItem`, `src/glib_delete_item.c`).
* **[interno] Volumi e directory.** Se nessun dispositivo corrisponde la
  ricerca prosegue dal puntatore nullo (`VolumeDeviceName`); il lock della
  directory madre viene troncato a 16 bit (`GetCurrentDirPath`, mai
  chiamata); `src/dir_paths.c`.
* **[interno] Stringhe e uscita di debug.** `strncat` non si ferma allo
  zero finale se il conteggio supera 65535 (`StrNCat`,
  `src/sasc_strings.c`); la lunghezza passata a `Write` è una parola dove
  serve un long (`DebugPrintf`, mai chiamata, `src/format_strings.c`); il
  riempimento di piani procede di mezza riga (`FillPlaneWords`, mai
  chiamata, `src/blitter.c`).
* **[interno] Liberare un personaggio nullo** mostra un messaggio e poi lo
  usa lo stesso; nessun chiamante lo fa. `FreePlayer`,
  `src/free_player.c`.

## Suono e musica

* **[raro] Arresto del suono.** Per la voce n si ferma il canale 3 - n:
  il contatore scende mentre le voci vengono percorse in avanti. Un
  campione può continuare sul canale sbagliato. `SndStop`,
  `src/sound_driver.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Rallentamento graduale del tempo.** La differenza di tempo è
  presa senza segno: un passaggio a un tempo più lento va storto. `SndTick`,
  `src/sound_driver.c`. Corretto con `POD_FIX_BUGS`.
* **[raro] Pitch bend.** Cambiando l'estensione del bend con la rotella
  sotto il centro lo scostamento è sbagliato fino al movimento successivo
  (`SndControlChange`); il byte basso del bend perde il riporto, senza
  effetto con dati MIDI sotto $80 (`SndPitchBend`); `src/sound_voices.c`.
  Corretto con `POD_FIX_BUGS` (con segno, come in `SndPitchBend`; la
  somma con il riporto).
* **[interno] Pedale del portamento.** Rilasciandolo si segna "nessuna
  ultima nota" nell'evento della partitura invece che nel canale; un
  controller fuori uso scrive un byte oltre l'evento. `SndControlChange`,
  `src/sound_voices.c`; `SndTick`, `src/sound_driver.c`.
* **[raro] Orologio su macchine PAL vecchie.** Su Kickstart anteriore al
  2.0 con schermo PAL il salto che doveva evitarlo non scatta mai e la
  frequenza viene presa da un campo che exec ha solo dalla V36.
  `SndInit`, `src/sound_driver_init.c`. Corretto con `POD_FIX_BUGS`.
* **[interno] Caricamento della musica.** Caricando solo gli strumenti si
  controlla un registro lasciato da `Read` invece dei flag
  dell'intestazione; caricando solo le partiture il file non viene chiuso
  e si restituisce l'ultimo risultato di DOS. `MusicLoadPerf`,
  `src/sound_driver.c`.
* **[interno] Dettagli del driver.** Allocando una voce con il bit 8 le
  voci si cercano all'indirizzo lasciato dal chiamante in A0 (nessuno lo
  fa; `SndAllocVoice`); l'offset dei registri audio è sommato come parola
  con segno (`SndStopChannel`); la maschera di un canale 32..63 è vuota
  (`CHANNEL_BIT`, `include/pod_shared.h`); la parte alta della durata di
  una nota e i bit bassi della mantissa di un periodo vengono dal
  chiamante, senza effetto sulle note usate (`NoteDuration`,
  `src/input_dialogs.c`; `SndPitchToPeriod`, `src/sound_voices.c`).

## Analisi statica (`tools/clang_analyze.sh`)

L'analizzatore di Clang trova 43 casi. Nessuno è un errore della
ricostruzione: i file oggetto sono identici a quelli dell'originale.

* **Errori dell'originale**, già descritti sopra: `CombatSweep`
  (`src/combat_sweep.c`), `CombatBlockNorthEast`
  (`src/combat_terrain.c`), `VolumeDeviceName` (`src/dir_paths.c`),
  `AddMenuBarGadgets` (`src/menu_bar.c`), `DestroyItem`
  (`src/combat_display.c`), `FreePlayer` (`src/free_player.c`),
  `MusicLoadPerf` (`src/sound_driver.c`), gli archivi GLIB
  (`src/glib_delete_item.c`, `src/glib_insert.c`,
  `src/glib_resize_item.c`, con un indice non valido).
* **Falsi positivi** (il percorso segnalato non si presenta):
  `ComputeHealTime` (chiamata solo con punti ferita persi, nessuna
  divisione per zero); `StackTreasureItem` e `RemoveEffect` (l'elemento
  è sempre nella lista); `ReadVault` (la lista è vuota dopo
  `FreeVaultItems`); `InsertSpellEntry` (il chiamante azzera gli id, la
  voce dopo l'ultima riga vale 0); `FormatCore` (nessun formato del gioco
  divide per zero o usa `%:`/`%;`/`%]` senza `%[`); `WaitMenuChoice`
  (lo `switch` copre tutti i casi); `MonsterTurn` (con `AiCanAttack`
  impostato il bersaglio non è nullo); `AttackTarget` (la direzione
  serve solo se il difensore è visibile, ed è impostata in quel caso);
  `SharePooledMoney` (il gruppo ha sempre almeno un personaggio
  giocante).
* **Assegnamenti mai letti** (`deadcode.DeadStores`, 17 casi): copie
  fedeli di scritture inutili dell'originale (contatori aggiornati dopo
  l'ultimo uso, indicatori azzerati prima di uscire, valori lasciati nei
  parametri come fa l'originale).
