"""Serwer TCP 1999 (asyncio, w osobnym watku). Odpowiada wylacznie z pamieci."""
import asyncio
import logging
import threading

from .protokol import BLAD, Dekoder, odpowiedz

log = logging.getLogger("cukier.tcp")


class SerwerTCP:
    def __init__(self, stan, adres="0.0.0.0", port=1999, bezczynnosc_s=30, maks_klientow=64, dozwolony=None):
        self.stan, self.adres, self.port = stan, adres, port
        self.bezczynnosc_s, self.maks = bezczynnosc_s, maks_klientow
        self.dozwolony = dozwolony or (lambda ip: True)
        self._ilu = 0
        self._petla = asyncio.new_event_loop()
        self._watek = threading.Thread(target=self._petla.run_forever, name="tcp", daemon=True)

    def start(self):
        self._watek.start()
        self._serwer = asyncio.run_coroutine_threadsafe(
            asyncio.start_server(self._klient, self.adres, self.port, limit=4096), self._petla).result(10)
        self.port = self._serwer.sockets[0].getsockname()[1]
        log.info("TCP: %s:%d", self.adres, self.port)

    def stop(self):
        async def zamknij():
            self._serwer.close()
            zadania = [t for t in asyncio.all_tasks() if t is not asyncio.current_task()]
            for t in zadania:
                t.cancel()
            await asyncio.gather(*zadania, return_exceptions=True)
        asyncio.run_coroutine_threadsafe(zamknij(), self._petla).result(10)
        self._petla.call_soon_threadsafe(self._petla.stop)
        self._watek.join(10)
        self._petla.close()

    async def _klient(self, czyt, pisz):
        adres = pisz.get_extra_info("peername")
        if self._ilu >= self.maks or not adres or not self.dozwolony(adres[0]):
            pisz.close()
            return
        self._ilu += 1
        try:
            dek = Dekoder()
            petla = asyncio.get_running_loop()
            # Termin odnawia tylko pelna ramka, wiec sam smiec nie trzyma polaczenia.
            termin = petla.time() + self.bezczynnosc_s
            while True:
                dane = await asyncio.wait_for(czyt.read(512), max(0.01, termin - petla.time()))
                if not dane:
                    break
                for tresc in dek.podaj(dane):
                    pisz.write(BLAD if tresc is None else odpowiedz(tresc, self.stan))
                    await asyncio.wait_for(pisz.drain(), self.bezczynnosc_s)
                    termin = petla.time() + self.bezczynnosc_s
        except (asyncio.TimeoutError, OSError, asyncio.CancelledError):
            pass
        except Exception:
            log.exception("Blad obslugi klienta TCP")
        finally:
            self._ilu -= 1
            pisz.close()
