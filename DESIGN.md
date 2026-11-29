# Man – AutoDoc-katselin AmigaOS 4:lle

Suunnitteluluonnos, versio 0.1 (29.11.2026)

## 1. Tavoite

Shell-komento, joka näyttää AutoDoc-tiedostoista yksittäisen funktion kuvauksen
tai sen osan (esim. pelkän SYNOPSIS-osion), samaan tapaan kuin Unixin `man`.

- **Vaihe 1:** vain `exec.doc`, ei indeksiä – tiedosto luetaan suoraan.
- **Lopputavoite:** indeksi kaikista AutoDoc-tiedostoista ja niiden funktioista,
  jolloin haku on nopea eikä käyttäjän tarvitse tietää, missä kirjastossa funktio on.

Ei-tavoitteet (ainakaan aluksi): GUI, AmigaGuide-muunnos, includejen/protojen
jäsentäminen.

## 2. Käyttöliittymä

Komento käyttää `ReadArgs()`-mallia, jotta se tuntuu Amiga-komennolta.

```
Man NAME,LIB=LIBRARY/K,SECTION/K,SEARCH/K,LIST/S,FILES/S,REBUILD/S,NOCOLOR/S,DOCPATH/K
```

| Argumentti   | Merkitys |
|--------------|----------|
| `NAME`       | Funktio tai kirjasto: `AllocVecTags`, `exec.library/AllocVecTags`, `exec/AllocVecTags`, `IExec->AllocVecTags`, `expansion.library/pci_device/ReadConfigByte`, `exec.library` (= kirjaston johdantoentryt kuten `--background--`, tai funktiolista jos niitä ei ole). AmigaDOS-kuvio sallittu: `#?Vec#?`, myös `*` |
| `LIB`        | Rajaa haun yhteen kirjastoon (moniselitteiset nimet, esim. `Obtain`/`Release`) |
| `SECTION`    | Näytä vain osio(t): `SYNOPSIS`, `INPUTS`, `RESULT`, `SEE ALSO`… Pilkuilla useita: `SECTION=SYNOPSIS,RESULT` |
| `LIST`       | Listaa nimet näyttämättä sisältöä (kirjaston kaikki funktiot tai kuvion osumat) |
| `SEARCH`     | Vapaatekstihaku: listaa entryt, joiden tekstissä hakusana on, ja ensimmäisen osuvan rivin. `NAME` (myös kuvio) tai `LIB` rajaa haettavat entryt. Hakusana on tavallista tekstiä (C-koodin `#include`, `Foo()`, `a\|b`, `*ptr` toimivat sellaisinaan); AmigaDOS-kuvio vain, jos siinä on `#?`, ja kuvio saa osua mihin kohtaan riviä tahansa. `LIST` jättää rivit pois |
| `FILES`      | Listaa indeksoidut AutoDoc-tiedostot |
| `REBUILD`    | Pakota indeksin uudelleenrakennus (vaihe 2) |
| `NOCOLOR`    | Ei korostuksia |
| `DOCPATH`    | AutoDoc-hakemistot puolipisteellä erotettuina, korvaa oletuksen `SDK:Documentation/AutoDocs`. Lainausmerkit pakollisia, koska `;` aloittaa shellissä kommentin: `DOCPATH="SDK:Documentation/AutoDocs;Work:MyLib/AutoDocs"` |

Esimerkkejä:

```
1> Man AllocVecTags
1> Man AllocVecTags SECTION=SYNOPSIS
1> Man exec.library LIST
1> Man #?Signal#? LIST
1> Man Obtain LIB=exec
```

Shellissä `>` ohjaa tulosteen, joten interface-muoto pitää lainata: `Man "IExec->AllocVec"`.

Paluukoodit: `RETURN_OK` (0), `RETURN_WARN` (5) = ei löytynyt / moniselitteinen,
`RETURN_ERROR` (10) = tiedostovirhe, `RETURN_FAIL` (20) = virheelliset argumentit.

Moniselitteisessä tapauksessa tulostetaan osumat (`exec.library/Obtain`,
`dos.library/Obtain`, …) ja palautetaan WARN. Jos mitään ei löydy, ehdotetaan
lähimpiä nimiä (etäisyys esim. Levenshtein, max 3 ehdotusta).

## 3. AutoDoc-formaatti

Kartoitettu 29.11.2026 SDK:n AutoDocs-hakemistosta: 171 tiedostoa, 6,2 Mt,
noin 3 100 entryä.

```
TABLE OF CONTENTS

exec.library/-copyright-
exec.library/AbortIO
...
^Lexec.library/AbortIO

   NAME
	AbortIO - attempt to abort an in-progress I/O request

   SYNOPSIS
   ...
^Lexpansion.library/pci_device/ReadConfigByte      expansion.library/pci_device/ReadConfigByte
```

### 3.1 Havainnot

**Entryjen rajat**

- Form feed (`0x0C`) on otsikkorivin **alussa samalla rivillä**: `^Lexec.library/AbortIO`.
- Tiedoston lopussa on usein tyhjä lohko viimeisen form feedin jälkeen.
- `docky.doc`-tiedostossa ei ole yhtään form feediä. Entryt alkavat sarakkeesta 0
  otsikkorivillä, jonka nimi löytyy sisällysluettelosta.

**Otsikkorivi**

- Muoto on `lib/nimi` ja usein toistona `lib/nimi` rivin oikeassa reunassa.
  exec.docissa toistoa ei ole.
- Pitkillä nimillä toisto on katkaistu vasemmalta ja **liimautunut ilman välilyöntiä**:
  `amigainput.library/AIN_SetDeviceParameterinput.library/AIN_SetDeviceParameter`.
  Purku: etsitään kohta, jossa loppuosa (sisältää `/`) on alkuosan loppu.
  Tämä tuotti sisällysluettelon mukaiset nimet kaikissa tiedostoissa paitsi
  docky.docissa (ei form feedejä) ja amissl.docissa, jonka sisällysluettelossa on
  virheellinen nimi.
- Kolmiosaiset nimet ovat **OS4-interfaceja**: `lib/interface/funktio`, esim.
  `expansion.library/pci_device/…`, `exec.library/debug/…`, `exec.library/MMU/…`,
  `i2c.resource/bus/…`, `openfirmware/main/…`, `application.library/prefsobjects/…`.
- Etuliite ei aina ole `.library`: `.device`, `.resource`, `.gadget`, `.image`, `.class`,
  `amiga.lib`, `libamiga.a`, pelkkä `docky`, `mounter`, `pasemi_dma`.
- Handler-dokumenteissa (`con-handler.doc` ym., 6 kpl) ei ole sisällysluetteloa;
  otsikko on esim. `con-handler/con_handler`.

**Entrytyypit**

- Funktioiden lisäksi entryinä on device-komentoja (`CMD_READ`), BOOPSI-metodeja
  (`OM_ADDMEMBER`), objektityyppejä (`ASOT_PORT`) ja erikoisentryjä.
- Erikoisentryt ovat muotoa `-nimi-` tai `--nimi--`: `-copyright-`,
  `--background--`, `--datasheet--`, `-introduction-`, `-messages-` jne.
- **86 nimeä esiintyy useammassa kirjastossa**, esim. `CMD_READ` (laitteet),
  `OpenDevice`, `AbortIO`, `BeginIO` (exec + laitteet + amiga.lib) ja
  `OM_ADDMEMBER` (luokat). Moniselitteisyyden käsittely on siis välttämätön.
- `bsdsocket.doc` sisältää kaikki 92 entryään kahdesti identtisinä. Jäsennin ohittaa
  entryn, jonka nimi ja teksti ovat samat kuin aiemman entryn samassa tiedostossa.

**SEE ALSO -viittaukset** (2 989 riviä)

- Muodot: `AllocVec()` (yleisin), `AllocVec`, `dos.library/Open()`,
  `IDOS->Open()`, `intuition/OpenWindowTags()`, `console.device/function/OpenDevice`.
- Seassa on include-tiedostoja (`exec/io.h`, `<dos/dos.h>`), escape-koodeja
  (`ESC[4m`), versioita (`2.0`) ja proosaa (`"Basic Object-Oriented Programming"`).

**Osiot**

- Yleisimmät otsikot: `NAME`, `FUNCTION`, `SYNOPSIS`, `SEE ALSO`, `INPUTS`, `RESULT`,
  `NOTES`, `BUGS`, `RESULTS`, `EXAMPLE`, `NOTE`, `TAGS`. Harvinaisempia mm.
  `IO REQUEST`, `ERRORS`, `WARNING`, `METHODS`, `ATTRIBUTES`, `SUPERCLASS`,
  `RETURNS`, `TEMPLATE`, `PREFACE`.
- `NAME`-otsikon sisennys on yleensä 3 välilyöntiä (2 260 kpl) tai 4 (578 kpl),
  harvoin 2 tai muu.
- Muut otsikot ovat 98 %:ssa samalla sisennyksellä kuin `NAME`. Eri sisennyksellä
  olevat isokirjaimiset rivit ovat enimmäkseen koodia tai tekstiä (`ENDIF`, `ELSE`,
  `NULL`, `FIONREAD`).
- Leipäteksti voi olla samalla sisennyksellä kuin otsikot (esim. con-handler.doc),
  joten pelkkä sisennys ei riitä; vaaditaan myös isot kirjaimet.

**Merkistö ja rivinvaihdot**

- 18 tiedostoa sisältää ISO-8859-1-merkkejä (lähinnä sitova välilyönti `0xA0`,
  `®`). 2 tiedostoa (`usbsys.doc`, `z.doc`) on UTF-8:aa.
- `exec.doc`-tiedostossa on 53 CRLF-riviä (SetTaskAffinity-entry), muuten LF.
- Tabulaattoreita käytetään sisennyksissä.

### 3.2 Jäsentimen säännöt

1. Luetaan tiedosto, poistetaan `\r` rivien lopusta.
2. Jos ensimmäinen ei-tyhjä rivi on `TABLE OF CONTENTS`, sitä seuraavat rivit
   ensimmäiseen otsikkoriviin asti ovat sisällysluettelo. Se päättyy riviin, joka
   alkaa form feedillä, on sisennetty, sisältää toisen sanan (toisto oikeassa
   reunassa) tai toistaa jo luetun nimen. Sisällysluetteloa käytetään vain apuna
   (sääntö 3) ja tarkistukseen, ei totuutena.
3. **Otsikkorivi** = rivi sarakkeessa 0, jonka ensimmäinen sana sisältää `/`, ja joko
   - rivi alkaa form feedillä, tai
   - sana löytyy sisällysluettelosta (docky.doc-tapaus).
4. Otsikon ensimmäisestä sanasta puretaan liimautunut toisto (ks. 3.1).
5. Nimi jaetaan `/`-merkeistä: ensimmäinen osa = kirjasto, viimeinen = nimi,
   välissä oleva osa (jos on) = interface.
6. Entry ulottuu seuraavaan otsikkoriviin tai tiedoston loppuun. Tyhjät lohkot ohitetaan.
7. Nimet `-x-` ja `--x--` merkitään erikoisentryiksi: ne näytetään kirjastohaulla
   (`Man exec.library`), mutta niitä ei tarjota ehdotuksina.
8. **Osion otsikko** = rivi, jonka sisennys (tabit laajennettuna 8:aan) on sama kuin
   entryn `NAME`-rivin ja joka koostuu vain isoista kirjaimista, numeroista,
   välilyönneistä ja `/()`-merkeistä. Jos `NAME`-riviä ei ole, käytetään entryn
   ensimmäisen tällaisen rivin sisennystä.
9. Merkistö: oletus ISO-8859-1, joka on AmigaOS:n oma merkistö. UTF-8-tiedostoissa
   muutama merkki näkyy väärin; muunnos UTF-8 → ISO-8859-1 voidaan lisätä myöhemmin,
   jos tiedosto tunnistetaan UTF-8:ksi.
10. Tabulaattorit laajennetaan 8 merkkiin vasta tulostettaessa.

SDK:n AutoDocit ovat tekijänoikeuden alaisia, joten niitä ei viedä repoon
(`AutoDocs/` on `.gitignore`-tiedostossa). Yksikkötestien aineisto on itse
kirjoitettua tekstiä, joka jäljittelee yllä lueteltuja poikkeamia. Jos
`AutoDocs/`-hakemisto on paikallisesti olemassa, `make test` ajaa lisäksi
tarkistukset kaikkia oikeita tiedostoja vastaan.

## 4. Arkkitehtuuri

```
src/main.cpp            ohjausvuo, tulostus Ctrl-C-tarkistuksella, paluukoodit
src/autodoc.*           skannaa tiedoston entryt (nimi + offset + pituus);
                        jäsentää yhden entryn osioiksi
src/lookup.*            kyselyn jäsennys, haku (tarkka, kuvio, kirjasto), ehdotukset
src/format.*            osiorajaus, tab-laajennus, korostus
src/platform.hpp        argumentit, tiedostot, tulostus, kuviohaku
  ├─ platform_amiga.cpp   IDOS: ReadArgs, Open/Read, ParsePatternNoCase …
  └─ platform_posix.cpp   host-testausta varten (macOS/Linux)
tests/tests.cpp         yksikkötestit + tarkistukset oikeita AutoDoceja vastaan
(vaihe 2) src/index.*   build / save / load
```

Keskeinen periaate: **jäsennin, indeksi ja formatointi ovat puhdasta C++:aa**, eivätkä
tiedä AmigaOS:stä mitään. Näin ne voidaan yksikkötestata hostilla oikeilla
AutoDoc-näytteillä, ja vain ohut `Platform`-kerros on Amiga-spesifinen.

Tietomalli:

```cpp
struct FileInfo {             // index.hpp
    std::string path;
    uint64_t    size;
    uint64_t    stamp;        // muutosaika, alustan oma yksikkö (Amiga: tickit 1978 alkaen)
};

struct Entry {                // autodoc.hpp
    std::string fullName;     // "exec.library/debug/StackTrace"
    std::string library;      // "exec.library"
    std::string interface;    // "pci_device", "debug" … tai tyhjä (= pääinterface)
    std::string name;         // "StackTrace"
    uint32_t    offset;       // tavuoffset tiedostossa
    uint32_t    length;       // entryn pituus tavuina
    bool        special;      // "-copyright-", "--background--"
    uint32_t    file;         // indeksi Index::files-taulukkoon
};
```

Näyttäminen: indeksistä löytyy `(file, offset, length)` → `ChangeFilePosition` +
yksi luku, ei koko tiedoston lukemista. Luetun tekstin pitää alkaa entryn nimellä;
muuten indeksi on vanhentunut ja käyttäjää neuvotaan ajamaan `REBUILD`.

## 5. Indeksi (vaihe 2)

Miksi indeksi: koko AutoDoc-hakemisto on arviolta useita megatavuja ja satoja
tiedostoja. Jokaisella haulla skannaaminen olisi hidasta vanhemmalla raudalla.

**Formaatti:** versioitu tekstitiedosto (helppo debugata, riittävän nopea ~10 000
entrylle). Binääriformaattiin siirrytään vain jos mittaukset sitä vaativat.

Rivit ovat sarkaimella erotettuja; viimeinen kenttä saa sisältää välilyöntejä.
Kirjasto, interface ja nimi johdetaan koko nimestä latauksen yhteydessä.

```
#MANINDEX 2
D	SDK:Documentation/AutoDocs
F	<id>	<koko>	<aikaleima>	SDK:Documentation/AutoDocs/exec.doc
E	<file-id>	<offset>	<pituus>	exec.library/debug/StackTrace
```

Kaikkien SDK:n AutoDocien (171 tiedostoa, 2 957 entryä) indeksi on noin 140 kt.

**Sijainti:** Man-komennon asennushakemisto (päätetty). Hakemisto löydetään näin:

1. `Man:`-assign, jos se on olemassa → `Man:Man.index`
2. muuten `PROGDIR:` → `PROGDIR:Man.index`

Huomioita:

- Man asennetaan omaan hakemistoonsa (ks. kohta 7.1), joten indeksi ei sotke
  `C:`-hakemistoa.
- `Man:` ratkaisee myös residenttiajon: silloin `PROGDIR:` ei välttämättä ole
  käytettävissä (`GetProgramDir()` voi palauttaa tyhjän lukon), mutta assign on.
  Jos kumpaakaan ei ole, annetaan selkeä virheilmoitus.
- Indeksiin tallennetaan myös luettelo AutoDoc-hakemistoista, joista se on
  rakennettu. Jos lista muuttuu, muuttuneet osat rakennetaan uudelleen.
- Jos asennushakemisto on kirjoitussuojattu, haku toimii silti suoraan
  skannaamalla (hitaammin), ja käyttäjälle kerrotaan, ettei indeksiä voitu tallentaa.
- DOS-pyyntöikkunat ("Please insert volume") on kytketty pois koko ajon ajaksi
  (`SetProcWindow(-1)`), joten puuttuva `DOCPATH`-levy antaa virheen eikä
  pysäytä komentoa.
- `Man:`-assignin olemassaolo tarkistetaan `FindDosEntry()`-funktiolla, ei
  `Lock()`-kutsulla.

**Ylläpito:**

- Puuttuva tai virheellinen indeksi → rakennetaan automaattisesti. Indeksiin ei
  luoteta: entryn alueen (offset + pituus) pitää mahtua tiedoston kokoon, muuten
  koko indeksi hylätään.
- Jos `DOCPATH`-hakemistoa ei voi lukea (taltio puuttuu), sen tiedostot säilyvät
  indeksissä vanhoin tiedoin, eikä niitä skannata uudelleen, kun taltio palaa.
- Ctrl-C indeksoinnin aikana keskeyttää ajon, eikä indeksiä tallenneta.
- AmigaOS-resurssit (tiedostokahvat, hakemistokonteksti, `RDArgs`) vapautetaan
  RAII-kääreillä myös silloin, kun muisti loppuu kesken (`main()` sieppaa `bad_alloc`in).
- `DOCPATH`in kaksoiskappaleet karsitaan (AmigaOS:ssä kirjainkoosta riippumatta),
  samoin saman tiedoston kaksoiskappaleet.
- Hakemistolistauksessa seurataan linkkejä: linkitetty `.doc` indeksoidaan
  kohteensa koon ja päiväyksen mukaan (`ExamineObject()` ratkaisee linkin).
- Kun tiedostoja pitää lukea, interaktiivisessa shellissä näytetään
  `Man: indexing N files...`.
- Jokaisella ajolla verrataan hakemistojen tiedostojen kokoa ja päiväystä
  indeksiin (pelkkä `ExamineDir`, ei tiedostojen lukemista). Muuttuneet tiedostot
  skannataan uudelleen, muut säilyvät.
- `REBUILD` pakottaa täyden rakennuksen.
- Kirjoitus väliaikaistiedostoon `Man.index.tmp`. Vanha indeksi siirretään
  nimelle `Man.index.old`, uusi nimetään `Man.index`iksi ja vanha poistetaan.
  `Rename()` toimii, vaikka toinen Man pitäisi vanhaa indeksiä auki. Indeksi ei ole
  koskaan puoliksi kirjoitettu; kahden `Rename()`-kutsun välissä sitä ei hetkeen ole
  lainkaan, jolloin samaan aikaan käynnistyvä Man rakentaa sen uudelleen.

**Haku:** indeksi ladataan `std::vector<Entry>`-taulukoksi ja käydään läpi
lineaarisesti. Noin 3 000 entryllä se riittää; lajittelu ja binäärihaku lisätään
vain, jos mittaukset sitä vaativat.

## 6. Tulostus

- Korostus ANSI/CSI-koodeilla (`ESC[1m` lihavointi osio-otsikoille ja funktion
  nimelle, `ESC[0m` palautus) vain kun `IsInteractive(Output())` ja ei `NOCOLOR`.
- `SEE ALSO` -viittaukset, jotka löytyvät indeksistä, alleviivataan (`ESC[4m`,
  `ESC[24m`). Entryn perään tulostetaan `See also:` -rivi, jossa viittaukset ovat
  täysin nimin (esim. `graphics.library/AllocBitMap`) kopioitavaksi seuraavaan
  komentoon. Rivillä ovat vain viittaukset toiseen kirjastoon ja viittaukset,
  joiden nimi yksinään on moniselitteinen; muut löytyvät pelkällä nimellä.
- Viittauksen selvitys: ilman etuliitettä ensin sama kirjasto ja interface, sitten
  sama kirjasto, sitten ainoa osuma koko indeksissä ja lopuksi ainoa `.library`-osuma.
  Moniselitteinen viittaus jätetään selvittämättä. Tokenit jaetaan pilkuista ja
  välilyönneistä; include-tiedostot, lainaukset ja escape-koodit ohitetaan.
  SDK:n AutoDoceissa 85 % viittaustokeneista selviää, loput ovat lähinnä proosaa.
- Sivutus: alkuun ei omaa sivutinta, vaan ohjataan `More`-komentoon tarvittaessa
  (`Man foo | More` tai `Man >T:x foo`). Oma `PAGE/S` myöhemmin, jos tarvetta.
- Tabulaattorit laajennetaan välilyönneiksi.

## 7. Työkalut ja käännös

- Kieli: C++20. `g++` natiivisti tai ppc-amigaos-g++
  ristiin, newlib (päätetty).
- Vain AmigaOS 4. Muiden alustojen (OS3, MorphOS) tuki ei ole tavoite;
  `Platform`-kerros on olemassa host-testausta varten, ei siirrettävyyden vuoksi.
- Poikkeukset: käytetään maltillisesti tai `-fno-exceptions`; virheet palautetaan
  arvoina (`std::optional`/tulostyyppi). Tämä pitää binäärin pienenä.
- `$VER:`-merkkijono ja `$STACK:`-cookie (esim. 64 kB).
- Makefilet alustoittain: `makefile.amigaos4` (Man) ja `makefile.macos`
  (`man-macos` ja testit, `make -f makefile.macos test`).
- Testirunko on oma minimaalinen (`CHECK`-makrot), ei ulkoisia riippuvuuksia.

### 7.1 Asennus

```
SYS:Utilities/Man/
    Man             komento
    Man.index       indeksi (syntyy ensimmäisellä ajolla)
    Man.readme
```

`S:User-Startup`-lisäys:

```
;BEGIN Man
Assign Man: SYS:Utilities/Man
Path Man: ADD
;END Man
```

- `Man:` osoittaa Man-komennon asennushakemistoon, jossa indeksi ja
  asetukset ovat. Asennuspaikan voi vaihtaa muuttamalla vain assignia.
- `Path Man: ADD` tekee komennosta ajettavan kaikista shelleistä ilman, että
  sitä kopioidaan `C:`-hakemistoon.
- AutoDoc-hakemistot: `DOCPATH`-argumentti, tai jos sitä ei anneta,
  `SDK:Documentation/AutoDocs`. Pysyvää asetusta ei ole; lisähakemistot
  annetaan esim. aliaksella:

  ```
  Alias Man Man:Man DOCPATH="SDK:Documentation/AutoDocs;Work:MyLib/AutoDocs" []
  ```

  Alias on shell-kohtainen, joten pysyvää käyttöä varten se lisätään
  `S:Shell-Startup`-tiedostoon.
- Indeksi muistaa, mistä hakemistoista se on rakennettu. Jos `DOCPATH` vaihtuu,
  uudet hakemistot skannataan ja poistuneiden hakemistojen entryt pudotetaan.
- Asennus tehdään aluksi käsin readmen ohjeilla. Installer-skripti voidaan tehdä
  myöhemmin.

## 8. Vaiheistus

**Vaihe 0 – formaatin kartoitus** (tehty 29.11.2026, tulokset kohdassa 3)

**Vaihe 1 – exec.library ilman indeksiä** (toteutettu ja testattu Amigalla 29.11.2026)
- `AutoDocParser`: entryjen skannaus + osiojäsennys, yksikkötestit.
- `Man NAME [SECTION=…] [LIST]` kovakoodatulla polulla
  `SDK:Documentation/AutoDocs/exec.doc` (ylikirjoitettavissa `DOCPATH`illa).
- Case-insensitive haku, `--background--`, `LIST`, ehdotukset.

**Vaihe 2 – kaikki AutoDocit ja indeksi** (toteutettu ja testattu Amigalla 29.11.2026)
- Hakemistoskannaus, indeksin rakennus/tallennus/lataus, inkrementaalinen päivitys.
- Kirjastoprefiksit (`exec/`, `exec.library/`, `IExec->`), `LIB`, moniselitteisyys.
- AmigaDOS-kuviot, `FILES`, `REBUILD`.
- `Man:`-assignin tunnistus, `DOCPATH` usealla hakemistolla.

**Vaihe 3 – mukavuudet** (toteutettu ja testattu Amigalla 29.11.2026)
- `SEARCH`-vapaatekstihaku. Koko indeksin haku kestää Amigalla noin sekunnin.
- `SEE ALSO` -viittausten selvitys, alleviivaus ja `See also:` -rivi. Rivi rajattiin
  myöhemmin viittauksiin, joita ei saa auki pelkällä nimellä (Amigalla testaamatta).
- Oma sivutin jätettiin pois (päätös 29.11.2026); sivutus hoidetaan `More`-komennolla.
  Interaktiivinen sivutin voisi myöhemmin käyttää samaa viittausten selvitystä.
- Indeksin versio nostettiin 2:een, joten vanha indeksi rakennetaan automaattisesti
  uudelleen.

## 9. Päätökset ja avoimet kysymykset

Päätetty (29.11.2026):

1. Komennon nimi: `Man`.
2. Indeksi asennushakemistossa: `Man:Man.index`, varalla `PROGDIR:Man.index`.
3. C-kirjasto: newlib.
4. AutoDoc-hakemistot: vain `DOCPATH`-argumentti (puolipiste-erotettu lista),
   oletuksena `SDK:Documentation/AutoDocs`. Ei pysyvää asetusta.
5. Vain AmigaOS 4; muut alustat eivät ole prioriteetti.
6. Asennus omaan hakemistoon; `Man:`-assign osoittaa siihen ja se lisätään
   polkuun `Path`-komennolla (kohta 7.1).

Ei avoimia kysymyksiä.

## 10. Julkaisun muistilista

- [ ] Versioksi 1.1 ja julkaisupäivä: `$VER`-merkkijono tiedostossa
      `src/platform_amiga.cpp`.
- [ ] Tarkista, ettei nimi `Man` ole jo käytössä Aminetissa tai OS4Depotissa.
- [ ] Tarkista README:n käyttö- ja asennusohje.
- [ ] `Man.readme` Aminetin tai OS4Depotin muodossa.
- [ ] Lisenssi, jos lähdekoodi julkaistaan.
