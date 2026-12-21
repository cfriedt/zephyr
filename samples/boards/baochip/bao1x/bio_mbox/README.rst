.. zephyr:code-sample:: bao1x-bio-mbox
   :name: Baochip bao1x BIO FIFOs
   :relevant-api: mbox_interface

   Exchange words with a BIO core of the bao1x through the FIFOs of the BIO.

Overview
********

The four BIO cores of the Baochip bao1x and its vex core share four FIFOs of eight words
of 32 bits. A BIO core reads and writes them as its registers ``x16`` to ``x19`` and stops
until the FIFO has a word, or room for one. The vex core uses them as the channels of a
:ref:`mailbox <mbox_api>`.

:ref:`sysbuild` builds two images for this sample: the one in ``bio_core`` for a BIO core,
which takes words from FIFO 0, adds one to each and puts the result into FIFO 1, and the
main image for the vex core, which embeds the first. The main image loads the BIO image
into BIO core 0, starts the core, sends words on channel 0 and prints the answers that it
receives on channel 1.

Building and Running
********************

.. zephyr-app-commands::
   :zephyr-app: samples/boards/baochip/bao1x/bio_mbox
   :board: bao1x/bao1x/vex/renode
   :goals: build run
   :west-args: --sysbuild
   :compact:

Sample Output
=============

.. code-block:: console

   *** Booting Zephyr OS build v4.5.0 ***
   Sent 40, BIO core 0 answered 41
   Sent 41, BIO core 0 answered 42
   Sent 42, BIO core 0 answered 43
   Sent 43, BIO core 0 answered 44
