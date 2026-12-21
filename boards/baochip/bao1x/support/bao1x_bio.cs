//
// Copyright (c) 2026 Baochip contributors
// SPDX-License-Identifier: Apache-2.0
//

using System;
using System.Collections.Generic;
using Antmicro.Renode.Core;
using Antmicro.Renode.Core.Structure.Registers;
using Antmicro.Renode.Peripherals.Bus;
using Antmicro.Renode.Peripherals.CPU;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    // The bao1x BIO, as far as starting and stopping the cores and passing words through
    // the four FIFOs that the cores and the vex core share.
    //
    // A BIO core reaches the FIFOs through x16 to x19, which block while a FIFO is empty or
    // full. The model knows the instructions "mv a0, x16" to "mv a0, x19", which take a word,
    // and "mv x16, a0" to "mv x19, a0", which put one, and repeats one that would block.
    public class Bao1xBio : BasicDoubleWordPeripheral, IKnownSize
    {
        public Bao1xBio(IMachine machine, BaseRiscV core0, BaseRiscV core1, BaseRiscV core2, BaseRiscV core3)
            : base(machine)
        {
            cores = new BaseRiscV[] { core0, core1, core2, core3 };
            fifos = new Queue<uint>[FifoCount];
            for(var i = 0; i < FifoCount; i++)
            {
                fifos[i] = new Queue<uint>();
            }

            Registers.Control.Define(this)
                .WithValueField(0, 4, out enable, name: "EN")
                .WithValueField(4, 4, out restart, FieldMode.Write, name: "RESTART")
                .WithValueField(8, 4, FieldMode.Write, name: "CLKDIV_RESTART")
                .WithReservedBits(12, 20)
                .WithWriteCallback((_, __) => Update());

            // RAM per core, number of cores, version of the design
            Registers.ConfigInfo.Define(this)
                .WithValueField(0, 32, FieldMode.Read, valueProviderCallback: _ => (4096u << 16) | (4u << 8) | 8u,
                    name: "CFGINFO");

            Registers.FifoLevel.Define(this)
                .WithValueField(0, 16, FieldMode.Read, valueProviderCallback: _ =>
                {
                    lock(fifos)
                    {
                        var levels = 0u;
                        for(var i = 0; i < FifoCount; i++)
                        {
                            levels |= (uint)fifos[i].Count << (4 * i);
                        }
                        return levels;
                    }
                }, name: "FLEVEL");

            Registers.TxFifo0.DefineMany(this, FifoCount, (register, i) => register
                .WithValueField(0, 32, FieldMode.Write, writeCallback: (_, value) => Put(i, (uint)value),
                    name: "TXF"));

            Registers.RxFifo0.DefineMany(this, FifoCount, (register, i) => register
                .WithValueField(0, 32, FieldMode.Read, valueProviderCallback: _ =>
                {
                    Get(i, out var value);
                    return value;
                }, name: "RXF"));

            foreach(var core in cores)
            {
                for(var i = 0; i < FifoCount; i++)
                {
                    var fifo = i;
                    var cpu = core;

                    // mv a0, x16 + fifo
                    cpu.InstallCustomInstruction(Pattern(0x00080513u | ((uint)fifo << 15)), _ =>
                    {
                        if(Get(fifo, out var value))
                        {
                            cpu.SetRegister(A0, value);
                        }
                        else
                        {
                            cpu.PC = cpu.PC.RawValue;
                        }
                    });

                    // mv x16 + fifo, a0
                    cpu.InstallCustomInstruction(Pattern(0x00050813u | ((uint)fifo << 7)), _ =>
                    {
                        if(!Put(fifo, (uint)cpu.GetRegister(A0).RawValue))
                        {
                            cpu.PC = cpu.PC.RawValue;
                        }
                    });
                }
            }
        }

        public override void Reset()
        {
            base.Reset();
            lock(fifos)
            {
                foreach(var fifo in fifos)
                {
                    fifo.Clear();
                }
            }
            Update();
        }

        public long Size => 0x1000;

        private static string Pattern(uint opcode)
        {
            return Convert.ToString(opcode, 2).PadLeft(32, '0');
        }

        private bool Put(int fifo, uint value)
        {
            lock(fifos)
            {
                if(fifos[fifo].Count >= FifoDepth)
                {
                    return false;
                }
                fifos[fifo].Enqueue(value);
                return true;
            }
        }

        private bool Get(int fifo, out uint value)
        {
            lock(fifos)
            {
                if(fifos[fifo].Count == 0)
                {
                    value = 0;
                    return false;
                }
                value = fifos[fifo].Dequeue();
                return true;
            }
        }

        private void Update()
        {
            for(var i = 0; i < cores.Length; i++)
            {
                if((restart.Value & (1u << i)) != 0)
                {
                    cores[i].PC = 0;
                }
                cores[i].IsHalted = (enable.Value & (1u << i)) == 0;
            }
        }

        private readonly BaseRiscV[] cores;
        private readonly Queue<uint>[] fifos;
        private IValueRegisterField enable;
        private IValueRegisterField restart;

        private const int FifoCount = 4;
        private const int FifoDepth = 8;
        private const int A0 = 10;

        private enum Registers
        {
            Control = 0x00,
            ConfigInfo = 0x04,
            FifoLevel = 0x0c,
            TxFifo0 = 0x10,
            RxFifo0 = 0x20,
        }
    }
}
